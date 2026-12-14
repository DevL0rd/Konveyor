#include "../dbus/fakekglobalaccel.h"
#include "fakekonveyor.h"

#include <KConfig>
#include <KConfigGroup>

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QTest>

#include <memory>

using Konveyor::Test::FakeKGlobalAccel;
using Konveyor::Test::FakeKonveyor;
using Konveyor::Test::PrivateSession;
using Konveyor::Test::ProgramResult;
using Konveyor::Test::writeFile;

class TestCliCommands : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init()
    {
        m_session = std::make_unique<PrivateSession>();
        QVERIFY(m_session->start());
    }

    void cleanup() { m_session.reset(); }

    void usageListsEveryCommandAndRequest()
    {
        for (const QStringList &arguments : {QStringList {}, QStringList {QStringLiteral("--help")}}) {
            const ProgramResult result = konveyor(arguments);
            QCOMPARE(result.exitCode, 0);
            for (const QString &word :
                {QStringLiteral("msg [--json] <request>"), QStringLiteral("validate [-c <path>]"), QStringLiteral("restore-shortcuts"),
                    QStringLiteral("windows"), QStringLiteral("workspaces"), QStringLiteral("outputs"), QStringLiteral("focused-window"),
                    QStringLiteral("focused-output"), QStringLiteral("binds"), QStringLiteral("action <name> [args]"),
                    QStringLiteral("load-config-file"), QStringLiteral("version"), QStringLiteral("config set")}) {
                QVERIFY2(result.out.contains(word), qPrintable(word));
            }
        }
    }

    void unknownCommandFails()
    {
        const ProgramResult result = konveyor({QStringLiteral("fly")});
        QCOMPARE(result.exitCode, 1);
        QCOMPARE(result.err, QStringLiteral("Error: unknown command: fly\n"));
        QCOMPARE(konveyor({QStringLiteral("--bogus")}).exitCode, 1);
    }

    void validateAcceptsAGoodConfig()
    {
        const QString path = m_session->dir(QStringLiteral("home")) + QStringLiteral("/good.kdl");
        QVERIFY(writeFile(path, "layout {\n    gaps 8\n}\n"));
        for (const QString &flag : {QStringLiteral("-c"), QStringLiteral("--config")}) {
            const ProgramResult result = konveyor({QStringLiteral("validate"), flag, path});
            QCOMPARE(result.exitCode, 0);
            QCOMPARE(result.out, QStringLiteral("Config is valid: %1\n").arg(path));
            QCOMPARE(result.err, QString());
        }
    }

    void validateAcceptsTheBundledDefault()
    {
        const ProgramResult result
            = konveyor({QStringLiteral("validate"), QStringLiteral("-c"), QStringLiteral(KONVEYOR_SOURCE_DIR "/data/default-config.kdl")});
        QCOMPARE(result.err, QString());
        QCOMPARE(result.exitCode, 0);
    }

    void validateRejectsABadConfig()
    {
        const QString path = m_session->dir(QStringLiteral("home")) + QStringLiteral("/bad.kdl");
        QVERIFY(writeFile(path, "layout {\n    gaps \"wide\"\n}\n"));
        const ProgramResult result = konveyor({QStringLiteral("validate"), QStringLiteral("-c"), path});
        QCOMPARE(result.exitCode, 1);
        QCOMPARE(result.out, QString());
        QVERIFY(!result.err.isEmpty());
    }

    void validateRejectsAMissingFile()
    {
        const ProgramResult result
            = konveyor({QStringLiteral("validate"), QStringLiteral("-c"), QStringLiteral("/nonexistent/config.kdl")});
        QCOMPARE(result.exitCode, 1);
        QVERIFY(result.err.contains(QStringLiteral("/nonexistent/config.kdl")));
    }

    void validatePrintsWarningsButPasses()
    {
        const QString path = m_session->dir(QStringLiteral("home")) + QStringLiteral("/warn.kdl");
        QVERIFY(writeFile(path, "include \"missing.kdl\" optional=true\nlayout {\n    gaps 8\n}\n"));
        const ProgramResult result = konveyor({QStringLiteral("validate"), QStringLiteral("-c"), path});
        QCOMPARE(result.exitCode, 0);
        QCOMPARE(result.err,
            QStringLiteral("warning: optional include not found: %1/missing.kdl\n").arg(m_session->dir(QStringLiteral("home"))));
        QCOMPARE(result.out, QStringLiteral("Config is valid: %1\n").arg(path));
    }

    void validateDefaultsToTheUserConfig()
    {
        const QString path = m_session->dir(QStringLiteral("config")) + QStringLiteral("/konveyor/config.kdl");
        QVERIFY(writeFile(path, "layout {\n    gaps 4\n}\n"));
        const ProgramResult result = konveyor({QStringLiteral("validate")});
        QCOMPARE(result.exitCode, 0);
        QCOMPARE(result.out, QStringLiteral("Config is valid: %1\n").arg(path));

        QProcessEnvironment environment = m_session->environment();
        const QString explicitPath = m_session->dir(QStringLiteral("home")) + QStringLiteral("/explicit.kdl");
        QVERIFY(writeFile(explicitPath, "layout {\n    gaps 2\n}\n"));
        environment.insert(QStringLiteral("KONVEYOR_CONFIG"), explicitPath);
        QCOMPARE(m_session->run(QStringLiteral(KONVEYOR_CLI), {QStringLiteral("validate")}, environment).out,
            QStringLiteral("Config is valid: %1\n").arg(explicitPath));
    }

    void validateNeedsAPathAfterTheFlag()
    {
        const ProgramResult result = konveyor({QStringLiteral("validate"), QStringLiteral("-c")});
        QCOMPARE(result.exitCode, 1);
        QVERIFY(result.err.startsWith(QStringLiteral("Error: ")));
    }

    void configSetAppliesOperationsDirectly()
    {
        const QString config = m_session->dir(QStringLiteral("home")) + QStringLiteral("/settings.kdl");
        QVERIFY(writeFile(config, "layout {\n    gaps 16\n}\n"));
        const QString operations = m_session->dir(QStringLiteral("home")) + QStringLiteral("/ops.json");
        QVERIFY(writeFile(operations,
            R"({"config":[{"op":"setValue","path":"layout/gaps","args":[8]},{"op":"setFlag","path":"disable-minimize","enabled":true}]})"));

        const ProgramResult result = konveyor({QStringLiteral("config"), QStringLiteral("set"), QStringLiteral("--no-dbus"),
            QStringLiteral("--operations"), operations, QStringLiteral("--file"), config});
        QCOMPARE(result.exitCode, 0);
        QCOMPARE(result.err, QString());
        QFile file(config);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QString text = QString::fromUtf8(file.readAll());
        QVERIFY(text.contains(QStringLiteral("gaps 8")));
        QVERIFY(text.contains(QStringLiteral("disable-minimize")));
    }

    void configSetRejectsInvalidOperations()
    {
        const QString config = m_session->dir(QStringLiteral("home")) + QStringLiteral("/settings.kdl");
        QVERIFY(writeFile(config, "layout {\n}\n"));
        const QString operations = m_session->dir(QStringLiteral("home")) + QStringLiteral("/bad-ops.json");
        QVERIFY(writeFile(operations, R"({"config":[{"op":"nope"}]})"));
        const ProgramResult result = konveyor({QStringLiteral("config"), QStringLiteral("set"), QStringLiteral("--no-dbus"),
            QStringLiteral("--operations"), operations, QStringLiteral("--file"), config});
        QCOMPARE(result.exitCode, 1);
        QVERIFY(result.err.contains(QStringLiteral("unknown config operation")));
    }

    void configSetFailsLoudlyOnAnUnreadableConfigAndKeepsIt()
    {
        const QString config = m_session->dir(QStringLiteral("home")) + QStringLiteral("/locked.kdl");
        QVERIFY(writeFile(config, "layout {\n    gaps 16\n}\n"));
        QVERIFY(QFile::setPermissions(config, QFileDevice::WriteOwner));
        const QString operations = m_session->dir(QStringLiteral("home")) + QStringLiteral("/ops2.json");
        QVERIFY(writeFile(operations, R"({"config":[{"op":"setValue","path":"layout/gaps","args":[8]}]})"));
        const ProgramResult result = konveyor({QStringLiteral("config"), QStringLiteral("set"), QStringLiteral("--no-dbus"),
            QStringLiteral("--operations"), operations, QStringLiteral("--file"), config});
        QVERIFY(QFile::setPermissions(config, QFileDevice::ReadOwner | QFileDevice::WriteOwner));
        QCOMPARE(result.exitCode, 1);
        QVERIFY(result.err.contains(QStringLiteral("cannot read")));
        QVERIFY(result.err.contains(config));
        QFile file(config);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(QString::fromUtf8(file.readAll()).contains(QStringLiteral("gaps 16")));
    }

    void configSetReportsAnUnreadableOperationsFile()
    {
        const QString missing = m_session->dir(QStringLiteral("home")) + QStringLiteral("/missing.json");
        const ProgramResult result = konveyor(
            {QStringLiteral("config"), QStringLiteral("set"), QStringLiteral("--no-dbus"), QStringLiteral("--operations"), missing});
        QCOMPARE(result.exitCode, 1);
        QVERIFY(result.err.contains(QStringLiteral("cannot read %1").arg(missing)));
    }

    void configSetWritesNothingWhenTheTaskbarPartIsInvalid()
    {
        const QString config = m_session->dir(QStringLiteral("home")) + QStringLiteral("/mixed.kdl");
        QVERIFY(writeFile(config, "layout {\n    gaps 16\n}\n"));
        const QString operations = m_session->dir(QStringLiteral("home")) + QStringLiteral("/mixed-ops.json");
        QVERIFY(writeFile(operations, R"({"config":[{"op":"setValue","path":"layout/gaps","args":[8]}],"taskbar":{"noSuchKey":1}})"));
        const ProgramResult result = konveyor({QStringLiteral("config"), QStringLiteral("set"), QStringLiteral("--no-dbus"),
            QStringLiteral("--operations"), operations, QStringLiteral("--file"), config});
        QCOMPARE(result.exitCode, 1);
        QVERIFY(result.err.contains(QStringLiteral("unknown taskbar setting")));
        QFile file(config);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(QString::fromUtf8(file.readAll()).contains(QStringLiteral("gaps 16")));
    }

    void configWithoutSetIsAnUnknownCommand()
    {
        for (const QStringList &arguments : {QStringList {QStringLiteral("config")}, QStringList {QStringLiteral("config"), QStringLiteral("get")}}) {
            const ProgramResult result = konveyor(arguments);
            QCOMPARE(result.exitCode, 1);
            QCOMPARE(result.err, QStringLiteral("Error: unknown command: config\n"));
        }
    }

    void configSetNeedsOperationsAndKnownOptions()
    {
        const ProgramResult missing = konveyor({QStringLiteral("config"), QStringLiteral("set"), QStringLiteral("--no-dbus")});
        QCOMPARE(missing.exitCode, 1);
        QCOMPARE(missing.err, QStringLiteral("Error: --operations is required\n"));

        const ProgramResult unknown = konveyor({QStringLiteral("config"), QStringLiteral("set"), QStringLiteral("--bogus")});
        QCOMPARE(unknown.exitCode, 1);
        QVERIFY2(unknown.err.contains(QStringLiteral("Unknown option")), qPrintable(unknown.err));
    }

    void configSetRejectsOperationsThatAreNotAJsonObject()
    {
        const QString operations = m_session->dir(QStringLiteral("home")) + QStringLiteral("/not-json.json");
        for (const QByteArray &contents : {QByteArray("{broken"), QByteArray("[1, 2]"), QByteArray()}) {
            QVERIFY(writeFile(operations, contents));
            const ProgramResult result = konveyor({QStringLiteral("config"), QStringLiteral("set"), QStringLiteral("--no-dbus"),
                QStringLiteral("--operations"), operations});
            QCOMPARE(result.exitCode, 1);
            QVERIFY2(result.err.startsWith(QStringLiteral("Error: invalid operations JSON")), qPrintable(result.err));
        }
    }

    void configSetReadsOperationsFromStandardInput()
    {
        const QString config = m_session->dir(QStringLiteral("home")) + QStringLiteral("/stdin.kdl");
        QVERIFY(writeFile(config, "layout {\n    gaps 16\n}\n"));
        QProcess process;
        process.setProcessEnvironment(m_session->environment());
        process.setWorkingDirectory(m_session->dir(QStringLiteral("home")));
        process.start(QStringLiteral(KONVEYOR_CLI),
            {QStringLiteral("config"), QStringLiteral("set"), QStringLiteral("--no-dbus"), QStringLiteral("--operations"), QStringLiteral("-"),
                QStringLiteral("--file"), config});
        QVERIFY(process.waitForStarted());
        process.write(R"({"config":[{"op":"setValue","path":"layout/gaps","args":[3]}]})");
        process.closeWriteChannel();
        QVERIFY(process.waitForFinished(30000));
        QCOMPARE(process.exitCode(), 0);
        QCOMPARE(QString::fromUtf8(process.readAllStandardError()), QString());
        QFile file(config);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(QString::fromUtf8(file.readAll()).contains(QStringLiteral("gaps 3")));
    }

    void configSetWithoutASessionBusWritesTheFiles()
    {
        QProcessEnvironment environment = m_session->environment();
        environment.insert(QStringLiteral("DBUS_SESSION_BUS_ADDRESS"), QStringLiteral("unix:path=/nonexistent/konveyor-test-bus"));
        const QString config = m_session->dir(QStringLiteral("home")) + QStringLiteral("/nobus.kdl");
        QVERIFY(writeFile(config, "layout {\n    gaps 16\n}\n"));
        const QString operations = m_session->dir(QStringLiteral("home")) + QStringLiteral("/nobus.json");
        QVERIFY(writeFile(operations, R"({"config":[{"op":"setValue","path":"layout/gaps","args":[9]}]})"));
        const ProgramResult result = m_session->run(QStringLiteral(KONVEYOR_CLI),
            {QStringLiteral("config"), QStringLiteral("set"), QStringLiteral("--operations"), operations, QStringLiteral("--file"), config},
            environment);
        QCOMPARE(result.exitCode, 0);
        QFile file(config);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(QString::fromUtf8(file.readAll()).contains(QStringLiteral("gaps 9")));
    }

    void configSetRefusesAnEditThatMakesTheConfigInvalid()
    {
        const QString config = m_session->dir(QStringLiteral("home")) + QStringLiteral("/invalid-edit.kdl");
        QVERIFY(writeFile(config, "layout {\n    gaps 16\n}\n"));
        const QString operations = m_session->dir(QStringLiteral("home")) + QStringLiteral("/invalid-edit.json");
        QVERIFY(writeFile(operations, R"({"config":[{"op":"setValue","path":"layout/gaps","args":["wide"]}]})"));
        const ProgramResult result = konveyor({QStringLiteral("config"), QStringLiteral("set"), QStringLiteral("--no-dbus"),
            QStringLiteral("--operations"), operations, QStringLiteral("--file"), config});
        QCOMPARE(result.exitCode, 1);
        QVERIFY2(result.err.startsWith(QStringLiteral("Error: the edited config is invalid")), qPrintable(result.err));
        QFile file(config);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(QString::fromUtf8(file.readAll()).contains(QStringLiteral("gaps 16")));
    }

    void configSetCreatesAMissingConfigFromTheShippedDefault()
    {
        const QString shipped = m_session->dir(QStringLiteral("data")) + QStringLiteral("/konveyor/default-config.kdl");
        QVERIFY(writeFile(shipped, "layout {\n    gaps 16\n}\n"));
        const QString config = m_session->dir(QStringLiteral("home")) + QStringLiteral("/fresh/config.kdl");
        const QString operations = m_session->dir(QStringLiteral("home")) + QStringLiteral("/fresh.json");
        QVERIFY(writeFile(operations, R"({"config":[{"op":"setValue","path":"layout/gaps","args":[5]}]})"));
        const ProgramResult result = konveyor({QStringLiteral("config"), QStringLiteral("set"), QStringLiteral("--no-dbus"),
            QStringLiteral("--operations"), operations, QStringLiteral("--file"), config});
        QCOMPARE(result.exitCode, 0);
        QVERIFY2(result.err.contains(QStringLiteral("No config at %1, creating it from %2").arg(config, shipped)), qPrintable(result.err));
        QFile file(config);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(QString::fromUtf8(file.readAll()).contains(QStringLiteral("gaps 5")));
    }

    void configSetNeedsAConfigOrAShippedDefault()
    {
        const QString config = m_session->dir(QStringLiteral("home")) + QStringLiteral("/nothing/config.kdl");
        const QString operations = m_session->dir(QStringLiteral("home")) + QStringLiteral("/nothing.json");
        QVERIFY(writeFile(operations, R"({"config":[{"op":"setValue","path":"layout/gaps","args":[5]}]})"));
        QProcessEnvironment environment = m_session->environment();
        environment.insert(QStringLiteral("XDG_DATA_DIRS"), m_session->dir(QStringLiteral("cache")));
        const QStringList arguments {QStringLiteral("config"), QStringLiteral("set"), QStringLiteral("--no-dbus"), QStringLiteral("--operations"),
            operations, QStringLiteral("--file"), config};
        const ProgramResult missing = m_session->run(QStringLiteral(KONVEYOR_CLI), arguments, environment);
        QCOMPARE(missing.exitCode, 1);
        QVERIFY2(missing.err.contains(QStringLiteral("no config at %1 and the shipped default config is not installed").arg(config)),
            qPrintable(missing.err));
        QVERIFY(!QFile::exists(config));

        const QString shipped = m_session->dir(QStringLiteral("data")) + QStringLiteral("/konveyor/default-config.kdl");
        QVERIFY(writeFile(shipped, "layout {\n}\n"));
        QVERIFY(QFile::setPermissions(shipped, QFileDevice::WriteOwner));
        const ProgramResult unreadable = m_session->run(QStringLiteral(KONVEYOR_CLI), arguments, environment);
        QVERIFY(QFile::setPermissions(shipped, QFileDevice::ReadOwner | QFileDevice::WriteOwner));
        QCOMPARE(unreadable.exitCode, 1);
        QVERIFY2(unreadable.err.contains(QStringLiteral("cannot read the shipped default config %1").arg(shipped)), qPrintable(unreadable.err));
        QVERIFY(!QFile::exists(config));
    }

    void configSetWritesTaskbarSettingsWithoutTouchingTheConfig()
    {
        const QString operations = m_session->dir(QStringLiteral("home")) + QStringLiteral("/taskbar.json");
        QVERIFY(writeFile(operations, R"({"taskbar":{"iconSize":48,"showApps":false}})"));
        const QString config = m_session->dir(QStringLiteral("home")) + QStringLiteral("/untouched.kdl");
        const ProgramResult result = konveyor({QStringLiteral("config"), QStringLiteral("set"), QStringLiteral("--no-dbus"),
            QStringLiteral("--operations"), operations, QStringLiteral("--file"), config});
        QCOMPARE(result.err, QString());
        QCOMPARE(result.exitCode, 0);
        QVERIFY(!QFile::exists(config));
        const KConfig taskbar(m_session->dir(QStringLiteral("config")) + QStringLiteral("/konveyor/taskbarrc"), KConfig::SimpleConfig);
        QCOMPARE(taskbar.group(QStringLiteral("General")).readEntry("iconSize", 0), 48);
        QCOMPARE(taskbar.group(QStringLiteral("General")).readEntry("showApps", true), false);
    }

    void configSetReportsTaskbarSettingsThatCannotBeWritten()
    {
        const QString directory = m_session->dir(QStringLiteral("config")) + QStringLiteral("/konveyor");
        QVERIFY(QDir().mkpath(directory));
        QVERIFY(QFile::setPermissions(directory, QFileDevice::ReadOwner | QFileDevice::ExeOwner));
        const QString operations = m_session->dir(QStringLiteral("home")) + QStringLiteral("/taskbar-locked.json");
        QVERIFY(writeFile(operations, R"({"taskbar":{"iconSize":48}})"));
        const ProgramResult result = konveyor(
            {QStringLiteral("config"), QStringLiteral("set"), QStringLiteral("--no-dbus"), QStringLiteral("--operations"), operations});
        QVERIFY(QFile::setPermissions(directory, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
        QCOMPARE(result.exitCode, 1);
        QVERIFY2(result.err.contains(QStringLiteral("the config was written but the taskbar settings were not")), qPrintable(result.err));
    }

    void configSetGoesThroughARunningKonveyor()
    {
        FakeKonveyor running;
        running.reply(QStringLiteral("SetConfig"), QString());
        QVERIFY(running.start(m_session->address()));
        const QString operations = m_session->dir(QStringLiteral("home")) + QStringLiteral("/live.json");
        QVERIFY(writeFile(operations, R"({"config":[{"op":"setValue","path":"layout/gaps","args":[7]}]})"));
        const ProgramResult result = konveyor({QStringLiteral("config"), QStringLiteral("set"), QStringLiteral("--operations"), operations});
        QCOMPARE(result.err, QString());
        QCOMPARE(result.exitCode, 0);
        const QList<QDBusMessage> calls = running.calls(QStringLiteral("SetConfig"));
        QCOMPARE(calls.size(), 1);
        QCOMPARE(calls.constFirst().arguments().constFirst().toString(), QStringLiteral(R"({"config":[{"args":[7],"op":"setValue","path":"layout/gaps"}]})"));
    }

    void configSetShowsWhatARunningKonveyorRefused()
    {
        FakeKonveyor running;
        running.reply(QStringLiteral("SetConfig"), QStringLiteral("layout/gaps is out of range"));
        QVERIFY(running.start(m_session->address()));
        const QString operations = m_session->dir(QStringLiteral("home")) + QStringLiteral("/refused.json");
        QVERIFY(writeFile(operations, R"({"config":[{"op":"setValue","path":"layout/gaps","args":[7]}]})"));
        const ProgramResult result = konveyor({QStringLiteral("config"), QStringLiteral("set"), QStringLiteral("--operations"), operations});
        QCOMPARE(result.exitCode, 1);
        QCOMPARE(result.err, QStringLiteral("Error: layout/gaps is out of range\n"));
    }

    void configSetReportsARunningKonveyorThatCannotBeCalled()
    {
        FakeKonveyor running;
        QVERIFY(running.start(m_session->address()));
        const QString operations = m_session->dir(QStringLiteral("home")) + QStringLiteral("/nocall.json");
        QVERIFY(writeFile(operations, R"({"config":[{"op":"setValue","path":"layout/gaps","args":[7]}]})"));
        const ProgramResult result = konveyor({QStringLiteral("config"), QStringLiteral("set"), QStringLiteral("--operations"), operations});
        QCOMPARE(result.exitCode, 1);
        QVERIFY2(result.err.startsWith(QStringLiteral("Error: Konveyor could not apply the settings: ")), qPrintable(result.err));
    }

    void configSetRefusesAFileWhileKonveyorRuns()
    {
        FakeKonveyor running;
        running.reply(QStringLiteral("SetConfig"), QString());
        QVERIFY(running.start(m_session->address()));
        const QString config = m_session->dir(QStringLiteral("home")) + QStringLiteral("/running.kdl");
        QVERIFY(writeFile(config, "layout {\n    gaps 16\n}\n"));
        const QString operations = m_session->dir(QStringLiteral("home")) + QStringLiteral("/running.json");
        QVERIFY(writeFile(operations, R"({"config":[{"op":"setValue","path":"layout/gaps","args":[7]}]})"));
        const ProgramResult result = konveyor(
            {QStringLiteral("config"), QStringLiteral("set"), QStringLiteral("--operations"), operations, QStringLiteral("--file"), config});
        QCOMPARE(result.exitCode, 1);
        QVERIFY(result.err.contains(QStringLiteral("--file cannot be used while Konveyor is running")));
        QVERIFY(running.calls(QStringLiteral("SetConfig")).isEmpty());
    }

    void restoreShortcutsGivesTheKeysBackAndForgetsThem()
    {
        FakeKGlobalAccel kglobalaccel;
        QVERIFY(kglobalaccel.start(m_session->address()));
        seedReleased();
        const ProgramResult result = konveyor({QStringLiteral("restore-shortcuts")});
        QCOMPARE(result.err, QString());
        QCOMPARE(result.exitCode, 0);
        QCOMPARE(result.out, QStringLiteral("Restored 1 KDE shortcuts\n"));
        QCOMPARE(kglobalaccel.keys(QStringLiteral("kwin"), QStringLiteral("Overview")),
            QList<QKeySequence> {QKeySequence(QStringLiteral("Meta+W"))});
        QVERIFY(releasedGroups().isEmpty());
    }

    void restoreShortcutsWithNothingSavedDoesNothing()
    {
        const ProgramResult result = konveyor({QStringLiteral("restore-shortcuts")});
        QCOMPARE(result.exitCode, 0);
        QCOMPARE(result.out, QStringLiteral("Restored 0 KDE shortcuts\n"));
    }

    void restoreShortcutsRefusesWhileKonveyorRuns()
    {
        FakeKonveyor running;
        QVERIFY(running.start(m_session->address()));
        seedReleased();
        const ProgramResult result = konveyor({QStringLiteral("restore-shortcuts")});
        QCOMPARE(result.exitCode, 1);
        QVERIFY(result.err.contains(QStringLiteral("Konveyor is still running")));
        QVERIFY(result.out.isEmpty());
        QCOMPARE(releasedGroups(), QStringList {QStringLiteral("kwin/Overview")});
    }

    void restoreShortcutsWithoutASessionBusHasNothingToProtect()
    {
        QProcessEnvironment environment = m_session->environment();
        environment.insert(QStringLiteral("DBUS_SESSION_BUS_ADDRESS"), QStringLiteral("unix:path=/nonexistent/konveyor-test-bus"));
        const ProgramResult result = m_session->run(QStringLiteral(KONVEYOR_CLI), {QStringLiteral("restore-shortcuts")}, environment);
        QCOMPARE(result.exitCode, 0);
        QCOMPARE(result.out, QStringLiteral("Restored 0 KDE shortcuts\n"));
    }

    void restoreShortcutsKeepsWhatKGlobalAccelRefused()
    {
        seedReleased();
        const ProgramResult result = konveyor({QStringLiteral("restore-shortcuts")});
        QCOMPARE(result.exitCode, 1);
        QCOMPARE(result.out, QStringLiteral("Restored 0 KDE shortcuts\n"));
        QVERIFY(result.err.contains(QStringLiteral("Error: could not restore 1 KDE shortcuts")));
        QCOMPARE(releasedGroups(), QStringList {QStringLiteral("kwin/Overview")});
    }

private:
    ProgramResult konveyor(const QStringList &arguments) const { return m_session->run(QStringLiteral(KONVEYOR_CLI), arguments); }

    QString stateFile() const { return m_session->dir(QStringLiteral("state")) + QStringLiteral("/konveyorstaterc"); }

    void seedReleased() const
    {
        KConfig config(stateFile(), KConfig::SimpleConfig);
        KConfigGroup entry = config.group(QStringLiteral("ReleasedShortcuts")).group(QStringLiteral("kwin/Overview"));
        entry.writeEntry("Component", QStringLiteral("kwin"));
        entry.writeEntry("Action", QStringLiteral("Overview"));
        entry.writeEntry("ComponentFriendlyName", QStringLiteral("KWin"));
        entry.writeEntry("ActionFriendlyName", QStringLiteral("Toggle Overview"));
        entry.writeEntry("Keys", QStringList {QStringLiteral("Meta+W")});
        config.syncNow();
    }

    QStringList releasedGroups() const
    {
        const KConfig config(stateFile(), KConfig::SimpleConfig);
        return config.group(QStringLiteral("ReleasedShortcuts")).groupList();
    }

    std::unique_ptr<PrivateSession> m_session;
};

QTEST_GUILESS_MAIN(TestCliCommands)
#include "test_cli_commands.moc"
