#include "touchrig.h"

namespace
{

int activeWorkspaceIndex(Layout::Engine &engine)
{
    for (const Layout::WorkspaceState &state : engine.workspaceStates()) {
        if (state.isActive) {
            return state.index;
        }
    }
    return 0;
}

}

class TestLayoutTouch : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void touchpadThreeFingerSwipeScrollsTheRow()
    {
        Rig rig;
        const auto first = rig.threeColumnsFocusedFirst();

        QVERIFY(rig.router.touchpadSwipeBegin(3, Output));
        QVERIFY(rig.router.touchpadSwipeUpdate(QPointF(-40.0, 2.0), 10));
        QVERIFY(rig.router.touchpadSwipeUpdate(QPointF(-1200.0, 0.0), 20));
        QVERIFY(rig.router.touchpadSwipeEnd());
        rig.fixture.settle();
        QVERIFY(rig.fixture.focused() != first);
        VERIFY_INVARIANTS(rig.fixture);
    }

    void touchpadWrongFingerCountIsLeftAlone()
    {
        Rig rig;
        rig.fixture.add();
        QVERIFY(!rig.router.touchpadSwipeBegin(5, Output));
        QVERIFY(!rig.router.touchpadSwipeUpdate(QPointF(-400.0, 0.0), 10));
        QVERIFY(!rig.router.touchpadSwipeEnd());
    }

    void touchpadVerticalSwipeSwitchesWorkspace()
    {
        Rig rig;
        rig.fixture.add();
        QCOMPARE(activeWorkspaceIndex(rig.fixture.engine()), 1);
        QVERIFY(rig.router.touchpadSwipeBegin(3, Output));
        rig.router.touchpadSwipeUpdate(QPointF(0.0, -30.0), 10);
        rig.router.touchpadSwipeUpdate(QPointF(0.0, -300.0), 20);
        rig.router.touchpadSwipeEnd();
        rig.fixture.advance(1);
        QCOMPARE(activeWorkspaceIndex(rig.fixture.engine()), 2);
        VERIFY_INVARIANTS(rig.fixture);
    }

    void swipeBackFromAnEmptyWorkspace()
    {
        Rig rig;
        rig.fixture.add();
        rig.fixture.perform(QStringLiteral("focus-workspace-down"));
        rig.fixture.advance(1);
        QCOMPARE(activeWorkspaceIndex(rig.fixture.engine()), 2);
        QVERIFY(rig.router.touchpadSwipeBegin(3, Output));
        rig.router.touchpadSwipeUpdate(QPointF(0.0, 30.0), 10);
        rig.router.touchpadSwipeUpdate(QPointF(0.0, 300.0), 20);
        rig.router.touchpadSwipeEnd();
        rig.fixture.advance(1);
        QCOMPARE(activeWorkspaceIndex(rig.fixture.engine()), 1);
    }

    void unnaturalSwipeGoesTheOtherWay()
    {
        Config::Config config = wideColumns();
        config.gestures.touchpad.naturalSwipe = false;
        Rig rig(config);
        rig.fixture.add();
        rig.fixture.perform(QStringLiteral("focus-workspace-down"));
        rig.fixture.add();
        rig.fixture.advance(1);
        const int start = activeWorkspaceIndex(rig.fixture.engine());
        rig.router.touchpadSwipeBegin(3, Output);
        rig.router.touchpadSwipeUpdate(QPointF(0.0, -30.0), 10);
        rig.router.touchpadSwipeUpdate(QPointF(0.0, -300.0), 20);
        rig.router.touchpadSwipeEnd();
        rig.fixture.advance(1);
        QCOMPARE(activeWorkspaceIndex(rig.fixture.engine()), start - 1);
    }

    void disabledDirectionPassesThrough()
    {
        Config::Config config = wideColumns();
        config.gestures.touchpad.verticalSwipe = Config::VerticalSwipe::Off;
        Rig rig(config);
        rig.fixture.add();
        QVERIFY(rig.router.touchpadSwipeBegin(3, Output));
        rig.router.touchpadSwipeUpdate(QPointF(0.0, -30.0), 10);
        QVERIFY(!rig.router.touchpadSwipeUpdate(QPointF(0.0, -300.0), 20));
        QVERIFY(!rig.router.touchpadSwipeEnd());
        rig.fixture.advance(1);
        QCOMPARE(activeWorkspaceIndex(rig.fixture.engine()), 1);
    }

    void touchpadFourFingerSwipeMergesColumns()
    {
        Rig rig;
        const auto a = rig.fixture.add(QStringLiteral("a"));
        const auto b = rig.fixture.add(QStringLiteral("b"));
        QCOMPARE(rig.fixture.state(b).columnIndex, 1);
        QVERIFY(rig.router.touchpadSwipeBegin(4, Output));
        QVERIFY(rig.router.touchpadSwipeUpdate(QPointF(-30.0, 0.0), 10));
        QVERIFY(rig.router.touchpadSwipeUpdate(QPointF(-150.0, 0.0), 20));
        QVERIFY(rig.router.touchpadSwipeEnd());
        rig.fixture.settle();
        QCOMPARE(rig.fixture.state(b).columnIndex, rig.fixture.state(a).columnIndex);
        QCOMPARE(rig.fixture.state(b).tileIndex, 1);

        QVERIFY(rig.router.touchpadSwipeBegin(4, Output));
        rig.router.touchpadSwipeUpdate(QPointF(30.0, 0.0), 10);
        rig.router.touchpadSwipeUpdate(QPointF(150.0, 0.0), 20);
        rig.router.touchpadSwipeEnd();
        rig.fixture.settle();
        QCOMPARE(rig.fixture.state(b).columnIndex, rig.fixture.state(a).columnIndex + 1);
        VERIFY_INVARIANTS(rig.fixture);
    }

    void touchscreenWindowSwipesRepeat()
    {
        Rig rig;
        const auto a = rig.fixture.add(QStringLiteral("a"));
        const auto b = rig.fixture.add(QStringLiteral("b"));
        rig.fourFingerTouchSwipe(QPointF(1060.0, 600.0), QPointF(-400.0, 0.0), 30);
        QCOMPARE(rig.fixture.state(b).columnIndex, rig.fixture.state(a).columnIndex);
        rig.fourFingerTouchSwipe(QPointF(1060.0, 600.0), QPointF(400.0, 0.0), 30);
        QCOMPARE(rig.fixture.state(b).columnIndex, rig.fixture.state(a).columnIndex + 1);
    }

    void fourFingerVerticalSwipeCarriesTheWindowToAnotherWorkspace()
    {
        Rig rig;
        rig.fixture.add(QStringLiteral("a"));
        const auto b = rig.fixture.add(QStringLiteral("b"));
        const int start = rig.fixture.state(b).workspaceIndex;
        rig.fourFingerTouchSwipe(rig.fixture.frame(b).center(), QPointF(0.0, 400.0), 8);
        QCOMPARE(rig.fixture.state(b).workspaceIndex, start + 1);
        VERIFY_INVARIANTS(rig.fixture);
    }

    void touchpadFourFingerVerticalSwipeMovesThroughTheColumnFirst()
    {
        Rig rig;
        const auto [a, b] = rig.twoRowColumn();
        rig.fixture.perform(QStringLiteral("focus-window-up"));
        rig.fixture.settle();
        QCOMPARE(rig.fixture.focused(), std::optional(a));
        QCOMPARE(rig.fixture.state(a).tileIndex, 0);
        const int start = rig.fixture.state(a).workspaceIndex;
        const auto swipeDown = [&rig] {
            QVERIFY(rig.router.touchpadSwipeBegin(4, Output));
            QVERIFY(rig.router.touchpadSwipeUpdate(QPointF(0.0, 30.0), 10));
            QVERIFY(rig.router.touchpadSwipeUpdate(QPointF(0.0, 150.0), 20));
            QVERIFY(rig.router.touchpadSwipeEnd());
            rig.fixture.settle();
        };
        swipeDown();
        QCOMPARE(rig.fixture.state(a).workspaceIndex, start);
        QCOMPARE(rig.fixture.state(a).columnIndex, rig.fixture.state(b).columnIndex);
        QCOMPARE(rig.fixture.state(a).tileIndex, 1);
        QCOMPARE(rig.fixture.state(b).tileIndex, 0);
        swipeDown();
        QCOMPARE(rig.fixture.state(a).workspaceIndex, start + 1);
        QCOMPARE(rig.fixture.state(b).workspaceIndex, start);
        VERIFY_INVARIANTS(rig.fixture);
    }

    void touchscreenFourFingerVerticalSwipeMovesTheWindowUnderTheFingers()
    {
        Rig rig;
        const auto [a, b] = rig.twoRowColumn();
        QCOMPARE(rig.fixture.focused(), std::optional(b));
        QCOMPARE(rig.fixture.state(a).tileIndex, 0);
        const int start = rig.fixture.state(a).workspaceIndex;
        rig.fourFingerTouchSwipe(rig.fixture.frame(a).center() - QPointF(0.0, 100.0), QPointF(0.0, 400.0), 20);
        QCOMPARE(rig.fixture.state(a).workspaceIndex, start);
        QCOMPARE(rig.fixture.state(a).columnIndex, rig.fixture.state(b).columnIndex);
        QCOMPARE(rig.fixture.state(a).tileIndex, 1);
        QCOMPARE(rig.fixture.state(b).tileIndex, 0);
        rig.fourFingerTouchSwipe(rig.fixture.frame(a).center() - QPointF(0.0, 150.0), QPointF(0.0, 400.0), 20);
        QCOMPARE(rig.fixture.state(a).workspaceIndex, start + 1);
        QCOMPARE(rig.fixture.state(b).workspaceIndex, start);
        VERIFY_INVARIANTS(rig.fixture);
    }

    void touchpadPinchFeedsTheZoomContinuously()
    {
        Rig rig;
        rig.fixture.add();
        QVERIFY(!rig.router.touchpadPinchBegin(3));
        QVERIFY(rig.zoom.begins.isEmpty());
        QVERIFY(rig.router.touchpadPinchBegin(4));
        QCOMPARE(rig.zoom.begins.size(), 1);
        QCOMPARE(rig.zoom.begins.first().device, Layout::GestureDevice::Touchpad);
        QVERIFY(!rig.zoom.begins.first().focus);
        QVERIFY(rig.router.touchpadPinchUpdate(0.9));
        QVERIFY(rig.router.touchpadPinchUpdate(0.7));
        QVERIFY(rig.router.touchpadPinchUpdate(1.5));
        QCOMPARE(rig.zoom.scales, QList<double>({0.9, 0.7, 1.5}));
        QVERIFY(rig.zoom.active);
        QVERIFY(rig.router.touchpadPinchEnd());
        QCOMPARE(rig.zoom.ends, 1);
    }

    void touchpadPinchOffIsNotTaken()
    {
        Config::Config config = wideColumns();
        config.gestures.touchpad.pinch = Config::PinchAction::Off;
        Rig rig(config);
        QVERIFY(!rig.router.touchpadPinchBegin(4));
        QVERIFY(rig.zoom.begins.isEmpty());
    }

    void touchpadSwipesDecideOnTheirOwnFingerCounts()
    {
        Rig rig;
        QVERIFY(rig.router.takesTouchpadSwipe(rig.router.config().touchpad.swipeFingers));
        QVERIFY(!rig.router.takesTouchpadSwipe(1));
    }
};

QTEST_GUILESS_MAIN(TestLayoutTouch)
#include "test_layout_touch.moc"
