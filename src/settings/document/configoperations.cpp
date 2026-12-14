#include "document/configoperations.h"

#include "document/configdocument.h"

#include <KConfigGroup>
#include <KConfigLoader>
#include <KSharedConfig>

#include <QFile>
#include <QJsonArray>
#include <QJsonValue>
#include <QSet>
#include <QStandardPaths>
#include <QStringList>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>

namespace Konveyor::Settings
{

namespace
{

QVariant jsonToVariant(const QJsonValue &value)
{
    switch (value.type()) {
    case QJsonValue::Null:
    case QJsonValue::Undefined:
        return QVariant();
    case QJsonValue::Bool:
        return value.toBool();
    case QJsonValue::Double: {
        const double number = value.toDouble();
        if (std::isfinite(number) && number == std::trunc(number) && number >= std::numeric_limits<int>::min()
            && number <= std::numeric_limits<int>::max()) {
            return static_cast<int>(number);
        }
        return number;
    }
    case QJsonValue::String:
        return value.toString();
    case QJsonValue::Array: {
        QVariantList list;
        for (const QJsonValue &entry : value.toArray()) {
            list.append(jsonToVariant(entry));
        }
        return list;
    }
    case QJsonValue::Object: {
        QVariantMap map;
        const QJsonObject object = value.toObject();
        for (auto it = object.constBegin(); it != object.constEnd(); ++it) {
            map.insert(it.key(), jsonToVariant(it.value()));
        }
        return map;
    }
    }
    return QVariant();
}

std::expected<QVariantMap, QString> nodeFromJson(const QJsonValue &value)
{
    if (!value.isObject()) {
        return std::unexpected(QStringLiteral("a node must be an object"));
    }
    const QJsonObject object = value.toObject();
    const QString name = object.value(QStringLiteral("name")).toString();
    if (name.isEmpty()) {
        return std::unexpected(QStringLiteral("a node needs a name"));
    }
    QVariantMap node {
        {QStringLiteral("name"), name},
        {QStringLiteral("args"), jsonToVariant(object.value(QStringLiteral("args"))).toList()},
        {QStringLiteral("props"), jsonToVariant(object.value(QStringLiteral("props"))).toMap()},
    };
    if (object.contains(QStringLiteral("children"))) {
        QVariantList children;
        for (const QJsonValue &child : object.value(QStringLiteral("children")).toArray()) {
            auto parsed = nodeFromJson(child);
            if (!parsed) {
                return std::unexpected(parsed.error());
            }
            children.append(*parsed);
        }
        node.insert(QStringLiteral("children"), children);
    }
    return node;
}

QString nodeName(const QString &path)
{
    return path.section(QLatin1Char('/'), -1).section(QLatin1Char('#'), 0, 0);
}

QVariantMap leafNode(const QString &path, const QVariantList &args, const QVariantMap &props)
{
    return QVariantMap {
        {QStringLiteral("name"), nodeName(path)},
        {QStringLiteral("args"), args},
        {QStringLiteral("props"), props},
    };
}

QString nodeIdentity(const QVariantMap &node, const QString &key)
{
    if (key == QLatin1String("name")) {
        return node.value(QStringLiteral("name")).toString();
    }
    if (key.startsWith(QLatin1String("args."))) {
        const int index = key.mid(5).toInt();
        return node.value(QStringLiteral("args")).toList().value(index).toString();
    }
    return QString();
}

std::expected<void, QString> applyOperation(ConfigDocument &document, const QJsonObject &operation)
{
    const QString op = operation.value(QStringLiteral("op")).toString();
    const QString path = operation.value(QStringLiteral("path")).toString();

    if (op == QLatin1String("setValue")) {
        if (path.isEmpty()) {
            return std::unexpected(QStringLiteral("setValue needs a path"));
        }
        const QVariantList args = jsonToVariant(operation.value(QStringLiteral("args"))).toList();
        const QVariantMap props = jsonToVariant(operation.value(QStringLiteral("props"))).toMap();
        const auto result = document.setNode(path, leafNode(path, args, props));
        if (!result) {
            return std::unexpected(result.error());
        }
        return {};
    }

    if (op == QLatin1String("setFlag")) {
        if (path.isEmpty()) {
            return std::unexpected(QStringLiteral("setFlag needs a path"));
        }
        if (!operation.value(QStringLiteral("enabled")).isBool()) {
            return std::unexpected(QStringLiteral("setFlag needs a boolean enabled"));
        }
        if (operation.value(QStringLiteral("enabled")).toBool()) {
            const auto result = document.setNode(path, leafNode(path, {}, {}));
            if (!result) {
                return std::unexpected(result.error());
            }
            return {};
        }
        const auto result = document.remove(path);
        if (!result) {
            return std::unexpected(result.error());
        }
        return {};
    }

    if (op == QLatin1String("setToggle")) {
        if (path.isEmpty()) {
            return std::unexpected(QStringLiteral("setToggle needs a path"));
        }
        const QString on = path + QLatin1String("/on");
        const QString off = path + QLatin1String("/off");
        auto result = document.remove(on);
        if (!result) {
            return std::unexpected(result.error());
        }
        result = document.remove(off);
        if (!result) {
            return std::unexpected(result.error());
        }
        const QString child = operation.value(QStringLiteral("enabled")).toBool(false) ? on : off;
        result = document.append(path, leafNode(child, {}, {}));
        if (!result) {
            return std::unexpected(result.error());
        }
        return {};
    }

    if (op == QLatin1String("setNode")) {
        if (path.isEmpty()) {
            return std::unexpected(QStringLiteral("setNode needs a path"));
        }
        auto node = nodeFromJson(operation.value(QStringLiteral("node")));
        if (!node) {
            return std::unexpected(node.error());
        }
        const auto result = document.setNode(path, *node);
        if (!result) {
            return std::unexpected(result.error());
        }
        return {};
    }

    if (op == QLatin1String("setCollection")) {
        const QString parent = operation.value(QStringLiteral("parent")).toString();
        const QString name = operation.value(QStringLiteral("name")).toString();
        const QString key = operation.value(QStringLiteral("key")).toString();
        if (name.isEmpty() || (key != QLatin1String("name") && key != QLatin1String("args.0") && key != QLatin1String("index"))) {
            return std::unexpected(QStringLiteral("setCollection needs a name and a supported key"));
        }

        const QVariantList existing = name == QLatin1String("*") ? document.allChildPaths(parent) : document.childPaths(parent, name);
        QSet<QString> kept;
        for (int i = 0; i < operation.value(QStringLiteral("nodes")).toArray().size(); ++i) {
            auto node = nodeFromJson(operation.value(QStringLiteral("nodes")).toArray().at(i));
            if (!node) {
                return std::unexpected(node.error());
            }
            QString target;
            if (key == QLatin1String("index")) {
                if (i < existing.size()) {
                    target = existing.at(i).toMap().value(QStringLiteral("path")).toString();
                }
            } else {
                const QString identity = nodeIdentity(*node, key);
                for (const QVariant &entry : existing) {
                    const QVariantMap candidate = entry.toMap();
                    const QString candidatePath = candidate.value(QStringLiteral("path")).toString();
                    if (kept.contains(candidatePath)) {
                        continue;
                    }
                    if (nodeIdentity(candidate.value(QStringLiteral("node")).toMap(), key) == identity) {
                        target = candidatePath;
                        break;
                    }
                }
            }
            if (target.isEmpty()) {
                const auto appended = document.append(parent, *node);
                if (!appended) {
                    return std::unexpected(appended.error());
                }
                continue;
            }
            const auto result = document.setNode(target, *node);
            if (!result) {
                return std::unexpected(result.error());
            }
            kept.insert(target);
        }
        for (const QVariant &entry : existing) {
            const QString path = entry.toMap().value(QStringLiteral("path")).toString();
            if (kept.contains(path)) {
                continue;
            }
            const auto result = document.remove(path);
            if (!result) {
                return std::unexpected(result.error());
            }
        }
        return {};
    }

    if (op == QLatin1String("remove")) {
        if (path.isEmpty()) {
            return std::unexpected(QStringLiteral("remove needs a path"));
        }
        const auto result = document.remove(path);
        if (!result) {
            return std::unexpected(result.error());
        }
        return {};
    }

    return std::unexpected(QStringLiteral("unknown config operation: ") + op);
}

KSharedConfig::Ptr taskbarConfig()
{
    const QString path = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/konveyor/taskbarrc");
    return KSharedConfig::openConfig(path, KConfig::SimpleConfig);
}

std::expected<std::unique_ptr<KConfigLoader>, QString> openTaskbarLoader()
{
    QFile schema(QStringLiteral(":/konveyor/taskbar.kcfg"));
    if (!schema.exists()) {
        return std::unexpected(QStringLiteral("The taskbar settings schema is not built into this program"));
    }
    return std::make_unique<KConfigLoader>(taskbarConfig(), &schema);
}

std::expected<void, QString> checkTaskbarValue(const KConfigLoader &loader, const QString &key, const QJsonValue &value)
{
    const KConfigSkeletonItem *item = loader.findItemByName(key);
    if (!item) {
        return std::unexpected(QStringLiteral("unknown taskbar setting: ") + key);
    }
    const QMetaType::Type type = static_cast<QMetaType::Type>(item->property().typeId());
    if (type == QMetaType::Bool && value.isBool()) {
        return {};
    }
    if (type == QMetaType::Int && value.isDouble()) {
        const double number = value.toDouble();
        if (number == std::trunc(number) && number >= std::numeric_limits<int>::min() && number <= std::numeric_limits<int>::max()) {
            return {};
        }
        return std::unexpected(QStringLiteral("taskbar setting ") + key + QStringLiteral(" must be an integer"));
    }
    if (type == QMetaType::QStringList && value.isArray()) {
        for (const QJsonValue &entry : value.toArray()) {
            if (!entry.isString()) {
                return std::unexpected(QStringLiteral("taskbar setting ") + key + QStringLiteral(" must be a list of strings"));
            }
        }
        return {};
    }
    return std::unexpected(QStringLiteral("invalid value for taskbar setting: ") + key);
}

}

std::expected<QString, QString> applyConfigOperations(const QString &text, const QJsonObject &batch)
{
    ConfigDocument document(text);
    for (const QJsonValue &value : batch.value(QStringLiteral("config")).toArray()) {
        if (!value.isObject()) {
            return std::unexpected(QStringLiteral("a config operation must be an object"));
        }
        if (const auto result = applyOperation(document, value.toObject()); !result) {
            return std::unexpected(result.error());
        }
    }
    return document.text();
}

std::expected<void, QString> validateTaskbarOperations(const QJsonObject &batch)
{
    const QJsonObject values = batch.value(QStringLiteral("taskbar")).toObject();
    if (values.isEmpty()) {
        return {};
    }
    const auto loader = openTaskbarLoader();
    if (!loader) {
        return std::unexpected(loader.error());
    }
    for (auto it = values.constBegin(); it != values.constEnd(); ++it) {
        if (const auto checked = checkTaskbarValue(**loader, it.key(), it.value()); !checked) {
            return std::unexpected(checked.error());
        }
    }
    return {};
}

std::expected<void, QString> applyTaskbarOperations(const QJsonObject &batch)
{
    if (const auto valid = validateTaskbarOperations(batch); !valid) {
        return valid;
    }
    const QJsonObject values = batch.value(QStringLiteral("taskbar")).toObject();
    if (values.isEmpty()) {
        return {};
    }
    const auto config = taskbarConfig();
    KConfigGroup group(config, QStringLiteral("General"));
    for (auto it = values.constBegin(); it != values.constEnd(); ++it) {
        const QJsonValue value = it.value();
        if (value.isArray()) {
            QStringList strings;
            for (const QJsonValue &entry : value.toArray()) {
                strings.append(entry.toString());
            }
            group.writeEntry(it.key(), strings);
        } else if (value.isBool()) {
            group.writeEntry(it.key(), value.toBool());
        } else {
            group.writeEntry(it.key(), static_cast<int>(value.toDouble()));
        }
    }
    if (!config->syncNow()) {
        return std::unexpected(QStringLiteral("Could not write %1").arg(config->name()));
    }
    return {};
}

}
