#include "sessionhelpers.h"

using namespace LayoutTest;

class TestLayoutSession : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void windowsReturnToTheirWorkspacesAndColumnsInAnyOrder_data()
    {
        QTest::addColumn<QStringList>("order");
        QTest::newRow("saved order") << QStringList {QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c"), QStringLiteral("d")};
        QTest::newRow("reversed") << QStringList {QStringLiteral("d"), QStringLiteral("c"), QStringLiteral("b"), QStringLiteral("a")};
        QTest::newRow("mixed") << QStringList {QStringLiteral("c"), QStringLiteral("a"), QStringLiteral("d"), QStringLiteral("b")};
        QTest::newRow("second workspace first")
            << QStringList {QStringLiteral("d"), QStringLiteral("a"), QStringLiteral("c"), QStringLiteral("b")};
    }

    void windowsReturnToTheirWorkspacesAndColumnsInAnyOrder()
    {
        QFETCH(QStringList, order);
        Fixture before;
        before.add(QStringLiteral("a"));
        before.add(QStringLiteral("b"));
        moveToWorkspace(before, before.add(QStringLiteral("c")), QStringLiteral("2"));
        moveToWorkspace(before, before.add(QStringLiteral("d")), QStringLiteral("2"));

        Session session(savedOf(before));
        QVERIFY(restoring(session));
        for (const QString &app : order) {
            session.open(app);
        }
        QCOMPARE(session.where(QStringLiteral("a")), QStringLiteral("1:0:0"));
        QCOMPARE(session.where(QStringLiteral("b")), QStringLiteral("1:1:0"));
        QCOMPARE(session.where(QStringLiteral("c")), QStringLiteral("2:0:0"));
        QCOMPARE(session.where(QStringLiteral("d")), QStringLiteral("2:1:0"));
        QVERIFY(!restoring(session));
        VERIFY_INVARIANTS(session.fixture);
    }

    void stackedWindowsReturnToTheirColumn_data()
    {
        QTest::addColumn<QStringList>("order");
        QTest::newRow("top first") << QStringList {QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c"), QStringLiteral("d")};
        QTest::newRow("bottom first") << QStringList {QStringLiteral("d"), QStringLiteral("c"), QStringLiteral("b"), QStringLiteral("a")};
        QTest::newRow("middle first") << QStringList {QStringLiteral("c"), QStringLiteral("d"), QStringLiteral("a"), QStringLiteral("b")};
    }

    void stackedWindowsReturnToTheirColumn()
    {
        QFETCH(QStringList, order);
        Fixture before;
        before.add(QStringLiteral("a"));
        before.add(QStringLiteral("b"));
        before.add(QStringLiteral("c"));
        before.perform(QStringLiteral("consume-or-expel-window-left"));
        before.add(QStringLiteral("d"));
        before.perform(QStringLiteral("consume-or-expel-window-left"));

        Session session(savedOf(before));
        for (const QString &app : order) {
            session.open(app);
        }
        QCOMPARE(session.where(QStringLiteral("a")), QStringLiteral("1:0:0"));
        QCOMPARE(session.where(QStringLiteral("b")), QStringLiteral("1:1:0"));
        QCOMPARE(session.where(QStringLiteral("c")), QStringLiteral("1:1:1"));
        QCOMPARE(session.where(QStringLiteral("d")), QStringLiteral("1:1:2"));
        VERIFY_INVARIANTS(session.fixture);
    }

    void widthsAndFloatingFramesReturn()
    {
        Fixture before;
        const auto narrow = before.add(QStringLiteral("narrow"));
        before.perform(QStringLiteral("set-column-width"), {QStringLiteral("30%")});
        const auto floating = before.add(QStringLiteral("floating"));
        before.perform(QStringLiteral("toggle-window-floating"));
        before.engine().setFloatingFrame(floating, QRectF(300, 200, 640, 480));
        before.settle();
        QVERIFY(before.state(floating).isFloating);

        Session session(savedOf(before));
        const auto restoredFloating = session.open(QStringLiteral("floating"));
        const auto restoredNarrow = session.open(QStringLiteral("narrow"));
        QCOMPARE(session.fixture.frame(restoredNarrow), before.frame(narrow));
        QVERIFY(session.fixture.state(restoredFloating).isFloating);
        QCOMPARE(session.fixture.frame(restoredFloating), before.frame(floating));
        VERIFY_INVARIANTS(session.fixture);
    }

    void onlyWindowsThatWereOpenAreRestored()
    {
        Session session(onTwoWorkspaces());
        const auto restored = session.open(QStringLiteral("b"));
        const auto extra = session.open(makeWindow(QStringLiteral("b"), QStringLiteral("another")), QStringLiteral("another"));
        const auto unknown = session.open(QStringLiteral("unknown"));
        QVERIFY(session.fixture.state(restored).isRestored);
        QVERIFY(!session.fixture.state(extra).isRestored);
        QVERIFY(!session.fixture.state(unknown).isRestored);
        QCOMPARE(session.fixture.state(extra).workspaceIndex, session.fixture.state(unknown).workspaceIndex);
        VERIFY_INVARIANTS(session.fixture);
    }

    void aWorkspaceIsMadeBelowWindowsThatOpenedOnTheirOwn()
    {
        Session session(onTwoWorkspaces());
        session.open(QStringLiteral("unknown"));
        session.open(QStringLiteral("b"));
        session.open(QStringLiteral("a"));
        QCOMPARE(session.fixture.state(session.windows.value(QStringLiteral("unknown"))).workspaceIndex, 1);
        QCOMPARE(session.fixture.state(session.windows.value(QStringLiteral("a"))).workspaceIndex, 1);
        QCOMPARE(session.fixture.state(session.windows.value(QStringLiteral("b"))).workspaceIndex, 2);
        VERIFY_INVARIANTS(session.fixture);
    }

    void namedWorkspacesAreFoundByName()
    {
        Config::Config config = instantConfig();
        config.workspaces = {namedWorkspace(QStringLiteral("web"))};
        Fixture before(config);
        before.add(QStringLiteral("a"));
        moveToWorkspace(before, before.add(QStringLiteral("b")), QStringLiteral("web"));

        config.workspaces = {namedWorkspace(QStringLiteral("chat")), namedWorkspace(QStringLiteral("web"))};
        Session session(savedOf(before), config);
        const auto b = session.open(QStringLiteral("b"));
        const auto a = session.open(QStringLiteral("a"));
        QCOMPARE(session.fixture.state(b).workspace, session.fixture.workspaceNamed(QStringLiteral("web")).id);
        QVERIFY(session.fixture.state(a).workspace != session.fixture.workspaceNamed(QStringLiteral("chat")).id);
        VERIFY_INVARIANTS(session.fixture);
    }

    void fixedWorkspacesAreUsedByNumber_data()
    {
        QTest::addColumn<int>("count");
        QTest::addColumn<int>("workspaceOfB");
        QTest::newRow("as many as before") << 4 << 3;
        QTest::newRow("fewer than before") << 2 << 1;
    }

    void fixedWorkspacesAreUsedByNumber()
    {
        QFETCH(int, count);
        QFETCH(int, workspaceOfB);
        Config::Config config = instantConfig();
        config.layout.fixedWorkspaceCount = 4;
        Fixture before(config);
        before.add(QStringLiteral("a"));
        moveToWorkspace(before, before.add(QStringLiteral("b")), QStringLiteral("3"));
        moveToWorkspace(before, before.add(QStringLiteral("c")), QStringLiteral("4"));

        config.layout.fixedWorkspaceCount = count;
        Session session(savedOf(before), config);
        const auto c = session.open(QStringLiteral("c"));
        const auto b = session.open(QStringLiteral("b"));
        const auto a = session.open(QStringLiteral("a"));
        QCOMPARE(session.fixture.state(a).workspaceIndex, 1);
        QCOMPARE(session.fixture.state(b).workspaceIndex, workspaceOfB);
        QCOMPARE(session.fixture.state(c).workspaceIndex, count);
        VERIFY_INVARIANTS(session.fixture);
    }

    void aWindowFromAMissingMonitorOpensOnOneThatIsThere()
    {
        Fixture before;
        before.addOutput(QStringLiteral("DP-2"), QRectF(1920, 0, 1920, 1080));
        before.addClient(
            makeWindow(QStringLiteral("a"), QStringLiteral("a")), Client(), Layout::ActivationPolicy::Focus, QStringLiteral("DP-2"));
        QCOMPARE(savedOf(before).windows.first().output, QStringLiteral("DP-2"));

        Session session(savedOf(before));
        const auto a = session.open(QStringLiteral("a"));
        QCOMPARE(session.fixture.state(a).output, QStringLiteral("DP-1"));
        QVERIFY(session.fixture.state(a).isRestored);

        Session other(savedOf(before));
        other.fixture.addOutput(QStringLiteral("HDMI-1"), QRectF(1920, 0, 1920, 1080));
        QVERIFY(restores(other.fixture, 300, makeWindow(QStringLiteral("a"), QStringLiteral("a")), QStringLiteral("HDMI-1")));
        QCOMPARE(other.fixture.state(300).output, QStringLiteral("HDMI-1"));
    }

    void nothingIsRestoredWithoutAMonitor()
    {
        Session session(onTwoWorkspaces());
        session.fixture.removeOutput(QStringLiteral("DP-1"));
        QVERIFY(!restores(session.fixture, 300, makeWindow(QStringLiteral("a"), QStringLiteral("a"))));
        session.fixture.stopReporting();
    }

    void theWindowThatHadFocusGetsItBack()
    {
        Fixture before;
        const auto a = before.add(QStringLiteral("a"));
        before.add(QStringLiteral("b"));
        moveToWorkspace(before, before.add(QStringLiteral("c")), QStringLiteral("2"));
        before.engine().activateWindow(a);
        before.settle();
        QCOMPARE(before.focused(), std::optional(a));

        Session session(savedOf(before));
        session.open(QStringLiteral("b"));
        const auto restored = session.open(QStringLiteral("a"));
        session.open(QStringLiteral("c"));
        QCOMPARE(session.fixture.focused(), std::optional(restored));
        QVERIFY(session.fixture.state(restored).onActiveWorkspace);
    }
};

QTEST_GUILESS_MAIN(TestLayoutSession)
#include "test_layout_session.moc"
