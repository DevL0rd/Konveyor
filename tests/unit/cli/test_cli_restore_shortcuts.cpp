#include "../dbus/fakekglobalaccel.h"
#include "fakekonveyor.h"

#include <KConfig>
#include <KConfigGroup>

#include <QProcess>
#include <QTest>

#include <memory>

using Konveyor::Test::FakeKGlobalAccel;
using Konveyor::Test::FakeKonveyor;
using Konveyor::Test::PrivateSession;
using Konveyor::Test::ProgramResult;

class TestCliRestoreShortcuts : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init()
    {
        m_session = std::make_unique<PrivateSession>();
        QVERIFY(m_session->start());
    }

    void cleanup() { m_session.reset(); }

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

QTEST_GUILESS_MAIN(TestCliRestoreShortcuts)
#include "test_cli_restore_shortcuts.moc"
