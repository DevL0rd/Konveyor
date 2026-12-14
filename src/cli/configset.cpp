#include "configset.h"

#include "config/loader.h"
#include "document/configoperations.h"
#include "ipc/dbusnames.h"
#include "store/configfile.h"

#include <QCommandLineParser>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QTextStream>

#include <cstdio>
#include <expected>

namespace Konveyor::Cli
{

namespace
{

std::expected<QString, QString> readOperations(const QString &path)
{
    QFile file;
    if (path == QLatin1String("-")) {
        if (!file.open(stdin, QIODevice::ReadOnly)) {
            return std::unexpected(QStringLiteral("cannot read standard input: %1").arg(file.errorString()));
        }
    } else {
        file.setFileName(path);
        if (!file.open(QIODevice::ReadOnly)) {
            return std::unexpected(QStringLiteral("cannot read %1: %2").arg(path, file.errorString()));
        }
    }
    return QString::fromUtf8(file.readAll());
}

std::expected<QString, QString> readConfigToEdit(const QString &path, QTextStream &err)
{
    if (QFileInfo::exists(path)) {
        const auto text = Settings::readConfigText(path);
        if (!text) {
            return std::unexpected(QStringLiteral("cannot read %1").arg(path));
        }
        return *text;
    }
    const QString shipped = QStandardPaths::locate(QStandardPaths::GenericDataLocation, QStringLiteral("konveyor/default-config.kdl"));
    if (shipped.isEmpty()) {
        return std::unexpected(QStringLiteral("no config at %1 and the shipped default config is not installed").arg(path));
    }
    const auto text = Settings::readConfigText(shipped);
    if (!text) {
        return std::unexpected(QStringLiteral("cannot read the shipped default config %1").arg(shipped));
    }
    err << QStringLiteral("No config at %1, creating it from %2\n").arg(path, shipped);
    return *text;
}

}

int runConfigSet(const QStringList &arguments, QTextStream &out, QTextStream &err)
{
    Q_UNUSED(out);

    QCommandLineParser parser;
    const QCommandLineOption operationsOption(
        QStringLiteral("operations"), QStringLiteral("JSON batch of operations ('-' reads stdin)"), QStringLiteral("path"));
    const QCommandLineOption fileOption(QStringLiteral("file"), QStringLiteral("config.kdl to edit"), QStringLiteral("path"));
    const QCommandLineOption noDbusOption(QStringLiteral("no-dbus"), QStringLiteral("Write files directly even if Konveyor is running"));
    parser.addOption(operationsOption);
    parser.addOption(fileOption);
    parser.addOption(noDbusOption);
    if (!parser.parse(QStringList {QStringLiteral("konveyor config set")} + arguments)) {
        err << parser.errorText() << '\n';
        return 1;
    }
    if (!parser.isSet(operationsOption)) {
        err << QStringLiteral("Error: --operations is required\n");
        return 1;
    }

    const auto raw = readOperations(parser.value(operationsOption));
    if (!raw) {
        err << QStringLiteral("Error: %1\n").arg(raw.error());
        return 1;
    }
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(raw->toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        err << QStringLiteral("Error: invalid operations JSON: %1\n").arg(parseError.errorString());
        return 1;
    }
    const QJsonObject batch = document.object();

    if (const auto valid = Settings::validateTaskbarOperations(batch); !valid) {
        err << QStringLiteral("Error: %1\n").arg(valid.error());
        return 1;
    }

    const QDBusConnectionInterface *bus = QDBusConnection::sessionBus().interface();
    if (!parser.isSet(noDbusOption) && bus && bus->isServiceRegistered(Ipc::dbusService)) {
        if (parser.isSet(fileOption)) {
            err << QStringLiteral("Error: --file cannot be used while Konveyor is running; add --no-dbus to write the file directly\n");
            return 1;
        }
        QDBusInterface interface(Ipc::dbusService, Ipc::dbusPath, Ipc::dbusInterface, QDBusConnection::sessionBus());
        const QDBusReply<QString> reply = interface.call(QStringLiteral("SetConfig"), QString::fromUtf8(QJsonDocument(batch).toJson(QJsonDocument::Compact)));
        if (!reply.isValid()) {
            err << QStringLiteral("Error: Konveyor could not apply the settings: %1\n").arg(reply.error().message());
            return 1;
        }
        if (!reply.value().isEmpty()) {
            err << QStringLiteral("Error: %1\n").arg(reply.value());
            return 1;
        }
        return 0;
    }

    const QString path = parser.isSet(fileOption) ? parser.value(fileOption) : Config::configPath();
    if (!batch.value(QStringLiteral("config")).toArray().isEmpty()) {
        const auto text = readConfigToEdit(path, err);
        if (!text) {
            err << QStringLiteral("Error: %1\n").arg(text.error());
            return 1;
        }
        auto edited = Settings::applyConfigOperations(*text, batch);
        if (!edited) {
            err << QStringLiteral("Error: %1\n").arg(edited.error());
            return 1;
        }
        if (const auto loaded = Config::loadString(*edited, path); !loaded) {
            err << QStringLiteral("Error: the edited config is invalid: %1\n").arg(loaded.error().toString());
            return 1;
        }
        if (const auto written = Settings::writeConfigText(path, *edited); !written) {
            err << QStringLiteral("Error: %1\n").arg(written.error());
            return 1;
        }
    }

    if (const auto written = Settings::applyTaskbarOperations(batch); !written) {
        err << QStringLiteral("Error: the config was written but the taskbar settings were not: %1\n").arg(written.error());
        return 1;
    }
    return 0;
}

}
