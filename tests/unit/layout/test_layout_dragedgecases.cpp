#include "helpers.h"

using namespace LayoutTest;

namespace
{

const QString Primary = QStringLiteral("DP-1");
const QString Secondary = QStringLiteral("DP-2");

Layout::WindowId addFloating(Fixture &fixture, const QString &appId)
{
    const Layout::WindowId id = fixture.add(appId);
    fixture.perform(QStringLiteral("toggle-window-floating"));
    return id;
}

}

class TestLayoutDragEdgeCases : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void aFloatingWindowDraggedOnTheOverviewHasNoInsertionRectangleAndStaysFloating()
    {
        Fixture fixture;
        const Layout::WindowId id = addFloating(fixture, QStringLiteral("a"));
        QVERIFY(fixture.state(id).isFloating);
        QVERIFY(fixture.engine().beginWindowDrag(id, fixture.frame(id).center(), Layout::WindowDragOptions {true}));
        fixture.engine().updateWindowDrag(QPointF(400, 400), Primary);
        fixture.engine().setWindowDragWorkspace(fixture.state(id).workspace);
        QVERIFY(!fixture.engine().outputStates().constFirst().dropHint.has_value());
        fixture.endDragAndSettle();
        QVERIFY(!fixture.engine().movingWindow().has_value());
        QVERIFY(fixture.state(id).isFloating);
        QCOMPARE(fixture.engine().workspaceStacks().constFirst().dropHint, std::nullopt);
    }

    void aDisabledInsertHintShowsNoRectangleOnTheOverviewDrag()
    {
        Config::Config config = instantConfig();
        config.layout.insertHint.enabled = false;
        Fixture fixture(config);
        const Layout::WindowId id = fixture.add(QStringLiteral("a"));
        fixture.add(QStringLiteral("b"));
        QVERIFY(fixture.engine().beginWindowDrag(id, fixture.frame(id).center(), Layout::WindowDragOptions {true}));
        fixture.engine().updateWindowDrag(QPointF(1500, 500), Primary);
        fixture.engine().setWindowDragWorkspace(fixture.state(id).workspace);
        QVERIFY(!fixture.engine().outputStates().constFirst().dropHint.has_value());
        QCOMPARE(fixture.engine().workspaceStacks().constFirst().dropHint, std::nullopt);
        fixture.engine().cancelWindowDrag();
    }

    void aCanvasDragIgnoresTheFloatingToggle()
    {
        Fixture fixture;
        const Layout::WindowId id = fixture.add(QStringLiteral("a"));
        fixture.add(QStringLiteral("b"));
        QVERIFY(fixture.engine().beginWindowDrag(id, fixture.frame(id).center(), Layout::WindowDragOptions {true}));
        QVERIFY(fixture.engine().toggleWindowDragFloating());
        fixture.engine().cancelWindowDrag();
        fixture.settle();
        QVERIFY(!fixture.state(id).isFloating);
    }

    void settingTheDragWorkspaceWithoutADragDoesNothing()
    {
        Fixture fixture;
        const Layout::WindowId id = fixture.add(QStringLiteral("a"));
        fixture.engine().setWindowDragWorkspace(fixture.state(id).workspace);
        QVERIFY(!fixture.engine().movingWindow().has_value());
        QVERIFY(!fixture.engine().outputStates().constFirst().dropHint.has_value());
    }

    void aDragTargetWorkspaceThatIsNotOnTheOutputFallsBackToThePointer()
    {
        Fixture fixture;
        fixture.add(QStringLiteral("a"));
        const Layout::WindowId id = fixture.add(QStringLiteral("b"));
        QVERIFY(fixture.engine().beginWindowDrag(id, fixture.frame(id).center(), Layout::WindowDragOptions {}));
        fixture.engine().updateWindowDrag(fixture.frame(id).center() + QPointF(400, 400), Primary);
        QCOMPARE(fixture.engine().movingWindow(), std::optional<Layout::WindowId>(id));
        QTest::ignoreMessage(QtCriticalMsg, QRegularExpression(QStringLiteral("target workspace 424242 is not on")));
        fixture.engine().setWindowDragWorkspace(Layout::WorkspaceId(424242));
        QVERIFY(fixture.engine().outputStates().constFirst().dropHint.has_value());
        fixture.engine().cancelWindowDrag();
        fixture.settle();
        QVERIFY(fixture.state(id).workspace != 0);
    }

    void removingTheWindowOfACanvasDragEndsTheDrag()
    {
        Fixture fixture;
        const Layout::WindowId id = fixture.add(QStringLiteral("a"));
        fixture.add(QStringLiteral("b"));
        QVERIFY(fixture.engine().beginWindowDrag(id, fixture.frame(id).center(), Layout::WindowDragOptions {true}));
        fixture.engine().removeWindow(id);
        fixture.settle();
        QVERIFY(!fixture.engine().windowState(id).has_value());
        QVERIFY(!fixture.engine().beginWindowDrag(id, QPointF(10, 10), Layout::WindowDragOptions {true}));
        QVERIFY(fixture.focused().has_value());
    }

    void removingTheOutputOfACanvasDragEndsTheDrag()
    {
        Fixture fixture;
        fixture.addOutput(Secondary, QRectF(1920, 0, 1920, 1080));
        const Layout::WindowId id = fixture.add(QStringLiteral("a"));
        fixture.add(QStringLiteral("b"));
        QVERIFY(fixture.engine().beginWindowDrag(id, fixture.frame(id).center(), Layout::WindowDragOptions {true}));
        fixture.engine().updateWindowDrag(QPointF(2400, 300), Secondary);
        fixture.removeOutput(Secondary);
        QVERIFY(!fixture.engine().movingWindow().has_value());
        QVERIFY(fixture.engine().windowState(id).has_value());
        QVERIFY(fixture.engine().beginWindowDrag(id, fixture.frame(id).center(), Layout::WindowDragOptions {true}));
        fixture.engine().cancelWindowDrag();
    }

    void movingAWorkspaceToASlotThatDoesNotExistChangesNothing()
    {
        Fixture fixture;
        fixture.add(QStringLiteral("a"));
        fixture.perform(QStringLiteral("focus-workspace-down"));
        fixture.add(QStringLiteral("b"));
        const QList<Layout::WorkspaceState> before = fixture.engine().workspaceStates();
        QVERIFY(before.size() >= 2);
        const int count = static_cast<int>(before.size());
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("there is no workspace")));
        fixture.engine().moveWorkspace(QStringLiteral("HDMI-9"), 1, 2);
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("there is no workspace")));
        fixture.engine().moveWorkspace(Primary, 0, 2);
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("there is no workspace")));
        fixture.engine().moveWorkspace(Primary, 1, 0);
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("there is no workspace")));
        fixture.engine().moveWorkspace(Primary, count + 1, 1);
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("there is no workspace")));
        fixture.engine().moveWorkspace(Primary, 1, count + 1);
        QCOMPARE(fixture.engine().workspaceStates(), before);
    }
};

QTEST_GUILESS_MAIN(TestLayoutDragEdgeCases)
#include "test_layout_dragedgecases.moc"
