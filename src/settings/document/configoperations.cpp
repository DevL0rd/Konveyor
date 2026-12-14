#include "document/configoperations.h"

#include "config/configflush.h"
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
#include <array>
#include <cmath>
#include <limits>
#include <memory>
#include <ranges>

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
        for (const auto &entry : value.toArray()) {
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
        for (const auto &child : object.value(QStringLiteral("children")).toArray()) {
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

using Applied = std::expected<void, QString>;

Applied appliedFrom(const EditResult &result)
{
    if (!result) {
        return std::unexpected(result.error());
    }
    return {};
}

Applied setValue(ConfigDocument &document, const QJsonObject &operation, const QString &path)
{
    const QVariantList args = jsonToVariant(operation.value(QStringLiteral("args"))).toList();
    const QVariantMap props = jsonToVariant(operation.value(QStringLiteral("props"))).toMap();
    return appliedFrom(document.setNode(path, leafNode(path, args, props)));
}

Applied setFlag(ConfigDocument &document, const QJsonObject &operation, const QString &path)
{
    if (!operation.value(QStringLiteral("enabled")).isBool()) {
        return std::unexpected(QStringLiteral("setFlag needs a boolean enabled"));
    }
    if (operation.value(QStringLiteral("enabled")).toBool()) {
        return appliedFrom(document.setNode(path, leafNode(path, {}, {})));
    }
    return appliedFrom(document.remove(path));
}

Applied setToggle(ConfigDocument &document, const QJsonObject &operation, const QString &path)
{
    const QString on = path + QLatin1String("/on");
    const QString off = path + QLatin1String("/off");
    for (const QString &stale : {on, off}) {
        if (const auto removed = document.remove(stale); !removed) {
            return appliedFrom(removed);
        }
    }
    const QString child = operation.value(QStringLiteral("enabled")).toBool(false) ? on : off;
    return appliedFrom(document.append(path, leafNode(child, {}, {})));
}

Applied setNode(ConfigDocument &document, const QJsonObject &operation, const QString &path)
{
    const auto node = nodeFromJson(operation.value(QStringLiteral("node")));
    if (!node) {
        return std::unexpected(node.error());
    }
    return appliedFrom(document.setNode(path, *node));
}

Applied removeNode(ConfigDocument &document, const QJsonObject &, const QString &path)
{
    return appliedFrom(document.remove(path));
}

QString collectionTarget(const QVariantList &existing, const QSet<QString> &kept, const QVariantMap &node, const QString &key, int index)
{
    if (key == QLatin1String("index")) {
        return index < existing.size() ? existing.at(index).toMap().value(QStringLiteral("path")).toString() : QString();
    }
    const QString identity = nodeIdentity(node, key);
    for (const QVariant &entry : existing) {
        const QVariantMap candidate = entry.toMap();
        const QString candidatePath = candidate.value(QStringLiteral("path")).toString();
        if (!kept.contains(candidatePath) && nodeIdentity(candidate.value(QStringLiteral("node")).toMap(), key) == identity) {
            return candidatePath;
        }
    }
    return QString();
}

Applied removeUnkept(ConfigDocument &document, const QVariantList &existing, const QSet<QString> &kept)
{
    for (const QVariant &entry : std::views::reverse(existing)) {
        const QString path = entry.toMap().value(QStringLiteral("path")).toString();
        if (kept.contains(path)) {
            continue;
        }
        if (const auto removed = document.remove(path); !removed) {
            return appliedFrom(removed);
        }
    }
    return {};
}

Applied setCollection(ConfigDocument &document, const QJsonObject &operation, const QString &)
{
    const QString parent = operation.value(QStringLiteral("parent")).toString();
    const QString name = operation.value(QStringLiteral("name")).toString();
    const QString key = operation.value(QStringLiteral("key")).toString();
    if (name.isEmpty() || (key != QLatin1String("name") && key != QLatin1String("args.0") && key != QLatin1String("index"))) {
        return std::unexpected(QStringLiteral("setCollection needs a name and a supported key"));
    }
    const QVariantList existing = name == QLatin1String("*") ? document.allChildPaths(parent) : document.childPaths(parent, name);
    const QJsonArray nodes = operation.value(QStringLiteral("nodes")).toArray();
    QSet<QString> kept;
    for (int i = 0; i < nodes.size(); ++i) {
        const auto node = nodeFromJson(nodes.at(i));
        if (!node) {
            return std::unexpected(node.error());
        }
        const QString target = collectionTarget(existing, kept, *node, key, i);
        if (target.isEmpty()) {
            if (const auto appended = document.append(parent, *node); !appended) {
                return appliedFrom(appended);
            }
            continue;
        }
        if (const auto result = document.setNode(target, *node); !result) {
            return appliedFrom(result);
        }
        kept.insert(target);
    }
    return removeUnkept(document, existing, kept);
}

struct OperationKind
{
    QLatin1StringView name;
    bool needsPath;
    Applied (*apply)(ConfigDocument &, const QJsonObject &, const QString &);
};

constexpr std::array<OperationKind, 6> OperationKinds {{
    {QLatin1StringView("setValue"), true, setValue},
    {QLatin1StringView("setFlag"), true, setFlag},
    {QLatin1StringView("setToggle"), true, setToggle},
    {QLatin1StringView("setNode"), true, setNode},
    {QLatin1StringView("setCollection"), false, setCollection},
    {QLatin1StringView("remove"), true, removeNode},
}};

Applied applyOperation(ConfigDocument &document, const QJsonObject &operation)
{
    const QString op = operation.value(QStringLiteral("op")).toString();
    const QString path = operation.value(QStringLiteral("path")).toString();
    const auto kind = std::ranges::find(OperationKinds, op, &OperationKind::name);
    if (kind == OperationKinds.end()) {
        return std::unexpected(QStringLiteral("unknown config operation: ") + op);
    }
    if (kind->needsPath && path.isEmpty()) {
        return std::unexpected(op + QStringLiteral(" needs a path"));
    }
    return kind->apply(document, operation, path);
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
        for (const auto &entry : value.toArray()) {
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
    for (const auto &value : batch.value(QStringLiteral("config")).toArray()) {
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
            for (const auto &entry : value.toArray()) {
                strings.append(entry.toString());
            }
            group.writeEntry(it.key(), strings);
        } else if (value.isBool()) {
            group.writeEntry(it.key(), value.toBool());
        } else {
            group.writeEntry(it.key(), static_cast<int>(value.toDouble()));
        }
    }
    if (!Konveyor::Config::flushConfig(*config)) {
        return std::unexpected(QStringLiteral("Could not write %1").arg(config->name()));
    }
    return {};
}

}
