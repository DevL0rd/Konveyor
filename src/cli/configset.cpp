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

std::expected<QJsonObject, QString> readBatch(const QString &source)
{
    const auto raw = readOperations(source);
    if (!raw) {
        return std::unexpected(raw.error());
    }
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(raw->toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        return std::unexpected(QStringLiteral("invalid operations JSON: %1").arg(parseError.errorString()));
    }
    QJsonObject batch = document.object();
    if (const auto valid = Settings::validateTaskbarOperations(batch); !valid) {
        return std::unexpected(valid.error());
    }
    return batch;
}

std::expected<void, QString> applyThroughKonveyor(const QJsonObject &batch)
{
    QDBusInterface interface(Ipc::dbusService, Ipc::dbusPath, Ipc::dbusInterface, QDBusConnection::sessionBus());
    const QDBusReply<QString> reply
        = interface.call(QStringLiteral("SetConfig"), QString::fromUtf8(QJsonDocument(batch).toJson(QJsonDocument::Compact)));
    if (!reply.isValid()) {
        return std::unexpected(QStringLiteral("Konveyor could not apply the settings: %1").arg(reply.error().message()));
    }
    if (!reply.value().isEmpty()) {
        return std::unexpected(reply.value());
    }
    return {};
}

std::expected<void, QString> editConfigFile(const QString &path, const QJsonObject &batch, QTextStream &err)
{
    const auto text = readConfigToEdit(path, err);
    if (!text) {
        return std::unexpected(text.error());
    }
    const auto edited = Settings::applyConfigOperations(*text, batch);
    if (!edited) {
        return std::unexpected(edited.error());
    }
    if (const auto loaded = Config::loadString(*edited, path); !loaded) {
        return std::unexpected(QStringLiteral("the edited config is invalid: %1").arg(loaded.error().toString()));
    }
    return Settings::writeConfigText(path, *edited);
}

std::expected<void, QString> applyToFiles(const QString &path, const QJsonObject &batch, QTextStream &err)
{
    if (!batch.value(QStringLiteral("config")).toArray().isEmpty()) {
        if (const auto edited = editConfigFile(path, batch, err); !edited) {
            return edited;
        }
    }
    if (const auto written = Settings::applyTaskbarOperations(batch); !written) {
        return std::unexpected(QStringLiteral("the config was written but the taskbar settings were not: %1").arg(written.error()));
    }
    return {};
}

bool konveyorIsRunning()
{
    const QDBusConnectionInterface *bus = QDBusConnection::sessionBus().interface();
    return bus && bus->isServiceRegistered(Ipc::dbusService);
}

int report(const std::expected<void, QString> &result, QTextStream &err)
{
    if (result) {
        return 0;
    }
    err << QStringLiteral("Error: %1\n").arg(result.error());
    return 1;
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
    const auto batch = readBatch(parser.value(operationsOption));
    if (!batch) {
        return report(std::unexpected(batch.error()), err);
    }
    if (!parser.isSet(noDbusOption) && konveyorIsRunning()) {
        if (parser.isSet(fileOption)) {
            err << QStringLiteral("Error: --file cannot be used while Konveyor is running; add --no-dbus to write the file directly\n");
            return 1;
        }
        return report(applyThroughKonveyor(*batch), err);
    }
    const QString path = parser.isSet(fileOption) ? parser.value(fileOption) : Config::configPath();
    return report(applyToFiles(path, *batch, err), err);
}

}
