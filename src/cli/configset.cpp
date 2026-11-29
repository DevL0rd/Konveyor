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
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QTextStream>

#include <cstdio>
#include <optional>

namespace Konveyor::Cli
{

namespace
{

std::optional<QString> readOperations(const QString &path)
{
    QFile file;
    if (path == QLatin1String("-")) {
        if (!file.open(stdin, QIODevice::ReadOnly)) {
            return std::nullopt;
        }
    } else {
        file.setFileName(path);
        if (!file.open(QIODevice::ReadOnly)) {
            return std::nullopt;
        }
    }
    return QString::fromUtf8(file.readAll());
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

    const QString raw = readOperations(parser.value(operationsOption)).value_or(QString());
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(raw.toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        err << QStringLiteral("Error: invalid operations JSON: %1\n").arg(parseError.errorString());
        return 1;
    }
    const QJsonObject batch = document.object();

    const QDBusConnectionInterface *bus = QDBusConnection::sessionBus().interface();
    if (!parser.isSet(noDbusOption) && bus && bus->isServiceRegistered(Ipc::dbusService)) {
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
        QString text = Settings::readConfigText(path).value_or(QString());
        if (text.isEmpty()) {
            const QString shipped = QStandardPaths::locate(QStandardPaths::GenericDataLocation, QStringLiteral("konveyor/default-config.kdl"));
            if (shipped.isEmpty()) {
                err << QStringLiteral("Error: no config at %1 and the shipped default config is not installed\n").arg(path);
                return 1;
            }
            text = Settings::readConfigText(shipped).value_or(QString());
        }
        auto edited = Settings::applyConfigOperations(text, batch);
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
        err << QStringLiteral("Error: %1\n").arg(written.error());
        return 1;
    }
    return 0;
}

}
