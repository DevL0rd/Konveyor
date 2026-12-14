#include "../dbus/fakekglobalaccel.h"
#include "fakekonveyor.h"

#include <KConfig>
#include <KConfigGroup>

#include <QFile>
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
            for (const QString &word : {QStringLiteral("msg [--json] <request>"), QStringLiteral("validate [-c <path>]"),
                     QStringLiteral("restore-shortcuts"), QStringLiteral("windows"), QStringLiteral("workspaces"),
                     QStringLiteral("outputs"), QStringLiteral("focused-window"), QStringLiteral("focused-output"), QStringLiteral("binds"),
                     QStringLiteral("action <name> [args]"), QStringLiteral("load-config-file"), QStringLiteral("version"),
                     QStringLiteral("config set")}) {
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

        const ProgramResult result = konveyor(
            {QStringLiteral("config"), QStringLiteral("set"), QStringLiteral("--no-dbus"), QStringLiteral("--operations"), operations,
                QStringLiteral("--file"), config});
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
        const ProgramResult result = konveyor({QStringLiteral("config"), QStringLiteral("set"), QStringLiteral("--no-dbus"),
            QStringLiteral("--operations"), missing});
        QCOMPARE(result.exitCode, 1);
        QVERIFY(result.err.contains(QStringLiteral("cannot read %1").arg(missing)));
    }

    void configSetWritesNothingWhenTheTaskbarPartIsInvalid()
    {
        const QString config = m_session->dir(QStringLiteral("home")) + QStringLiteral("/mixed.kdl");
        QVERIFY(writeFile(config, "layout {\n    gaps 16\n}\n"));
        const QString operations = m_session->dir(QStringLiteral("home")) + QStringLiteral("/mixed-ops.json");
        QVERIFY(writeFile(operations,
            R"({"config":[{"op":"setValue","path":"layout/gaps","args":[8]}],"taskbar":{"noSuchKey":1}})"));
        const ProgramResult result = konveyor({QStringLiteral("config"), QStringLiteral("set"), QStringLiteral("--no-dbus"),
            QStringLiteral("--operations"), operations, QStringLiteral("--file"), config});
        QCOMPARE(result.exitCode, 1);
        QVERIFY(result.err.contains(QStringLiteral("unknown taskbar setting")));
        QFile file(config);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(QString::fromUtf8(file.readAll()).contains(QStringLiteral("gaps 16")));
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
