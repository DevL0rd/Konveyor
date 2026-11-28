#include "tabhelpers.h"

using namespace LayoutTest;

namespace
{

Config::Config animatedConfig()
{
    Config::Config config;
    config.animations.enabled = true;
    config.overview.enabled = false;
    config.layout.alwaysExpandSingleColumn = false;
    return config;
}

Config::Config ringConfig(Config::FocusRingTransition mode)
{
    Config::Config config = animatedConfig();
    config.layout.focusRing.enabled = true;
    config.layout.focusRingTransition = mode;
    return config;
}

struct NativeWorkspaces
{
    Fixture fixture;
    Layout::WindowId first = 0;
    Layout::WindowId second = 0;

    explicit NativeWorkspaces(const Config::Config &config = animatedConfig())
        : fixture(config)
    {
        fixture.engine().setNativeDesktopPresentation(true);
        first = fixture.add();
        fixture.advance(4000);
        fixture.perform(QStringLiteral("focus-workspace-down"));
        second = fixture.add();
        fixture.advance(4000);
        fixture.perform(QStringLiteral("focus-workspace-up"));
        fixture.advance(4000);
    }
};

}

class TestLayoutNativeDesktops : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void kdeDesktopSwitchKeepsBothDesktopsLocal()
    {
        NativeWorkspaces row;
        Fixture &fixture = row.fixture;
        const auto first = row.first;
        const auto second = row.second;
        const QRectF firstFrame = fixture.frame(first);
        const QRectF secondFrame = fixture.frame(second);
        QVERIFY(fixture.state(first).visible);
        QVERIFY(!fixture.state(second).visible);
        QCOMPARE(firstFrame.y(), secondFrame.y());

        fixture.engine().focusWorkspace(QStringLiteral("DP-1"), 2);
        fixture.settle();
        QVERIFY(!fixture.engine().isWorkspaceTransitioning());
        for (int step : {0, 50, 4000}) {
            fixture.advance(step);
            QCOMPARE(fixture.state(first).renderFrame, firstFrame);
            QCOMPARE(fixture.state(first).targetFrame, firstFrame);
            QCOMPARE(fixture.state(second).renderFrame, secondFrame);
            QCOMPARE(fixture.state(second).targetFrame, secondFrame);
            QVERIFY(!fixture.state(first).visible);
            QVERIFY(fixture.state(second).visible);
            QCOMPARE(fixture.engine().windowAt(secondFrame.center()), std::optional(second));
            QCOMPARE(fixture.engine().outputStates().first().transitionProgress, 1.0);
        }
        fixture.setConfig(animatedConfig());
        QCOMPARE(fixture.state(first).targetFrame, firstFrame);
        fixture.engine().focusWorkspace(QStringLiteral("DP-1"), 1);
        QCOMPARE(fixture.state(first).renderFrame, firstFrame);
        QCOMPARE(fixture.state(second).renderFrame, secondFrame);
        QVERIFY(!fixture.engine().isWorkspaceTransitioning());
        VERIFY_INVARIANTS(fixture);
    }

    void keyboardSwitchMovesBothWorkspacesLikeASwipe()
    {
        NativeWorkspaces row;
        Fixture &fixture = row.fixture;
        const auto first = row.first;
        const auto second = row.second;
        const QRectF firstFrame = fixture.frame(first);
        const QRectF secondFrame = fixture.frame(second);
        QVERIFY(!fixture.engine().isWorkspaceTransitioning());

        fixture.perform(QStringLiteral("focus-workspace-down"));
        QVERIFY(fixture.engine().isWorkspaceTransitioning());
        QVERIFY(fixture.engine().isAnimating());
        fixture.advance(50);
        QVERIFY(fixture.state(first).visible);
        QVERIFY(fixture.state(second).visible);
        QVERIFY(!fixture.state(first).onActiveWorkspace);
        QVERIFY(fixture.state(second).onActiveWorkspace);
        QVERIFY(fixture.state(first).renderFrame.y() < firstFrame.y());
        QVERIFY(fixture.state(second).renderFrame.y() > secondFrame.y());
        QCOMPARE(fixture.state(second).targetFrame, secondFrame);
        const double progress = fixture.engine().outputStates().first().transitionProgress;
        QVERIFY(progress > 0.0);
        QVERIFY(progress < 1.0);

        fixture.advance(4000);
        QVERIFY(!fixture.engine().isWorkspaceTransitioning());
        QVERIFY(!fixture.state(first).visible);
        QVERIFY(fixture.state(second).visible);
        QCOMPARE(fixture.state(first).renderFrame, firstFrame);
        QCOMPARE(fixture.state(second).renderFrame, secondFrame);
        QCOMPARE(fixture.engine().outputStates().first().transitionProgress, 1.0);
        VERIFY_INVARIANTS(fixture);
    }

    void aReleasedSwipeStaysATransitionUntilItSettles()
    {
        NativeWorkspaces row;
        Fixture &fixture = row.fixture;
        fixture.engine().beginWorkspaceSwipe(QStringLiteral("DP-1"), true);
        QVERIFY(fixture.engine().isWorkspaceTransitioning());
        fixture.engine().updateWorkspaceSwipe(60.0, fixture.elapsed() + 1, true);
        fixture.engine().endWorkspaceSwipe(true);
        QVERIFY(fixture.engine().isWorkspaceTransitioning());
        fixture.advance(4000);
        QVERIFY(!fixture.engine().isWorkspaceTransitioning());
        VERIFY_INVARIANTS(fixture);
    }

    void rideKeepsTheRingOnTheArrivingWindowOnly()
    {
        NativeWorkspaces row(ringConfig(Config::FocusRingTransition::Ride));
        Fixture &fixture = row.fixture;
        QVERIFY(fixture.state(row.first).focusRing.enabled);
        QCOMPARE(fixture.state(row.first).focusRing.opacity, 1.0);
        fixture.perform(QStringLiteral("focus-workspace-down"));
        fixture.advance(50);
        QVERIFY(!fixture.state(row.first).focusRing.enabled);
        QVERIFY(fixture.state(row.second).focusRing.enabled);
        QCOMPARE(fixture.state(row.second).focusRing.opacity, 1.0);
        VERIFY_INVARIANTS(fixture);
    }

    void crossfadeFadesTheLeavingRingOutAndTheArrivingRingIn()
    {
        NativeWorkspaces row(ringConfig(Config::FocusRingTransition::Crossfade));
        Fixture &fixture = row.fixture;
        fixture.perform(QStringLiteral("focus-workspace-down"));
        fixture.advance(50);
        const Layout::DecorationState leaving = fixture.state(row.first).focusRing;
        const Layout::DecorationState arriving = fixture.state(row.second).focusRing;
        QVERIFY(leaving.enabled);
        QVERIFY(arriving.enabled);
        QVERIFY(leaving.opacity > 0.0);
        QVERIFY(leaving.opacity < 1.0);
        QVERIFY(arriving.opacity > 0.0);
        QVERIFY(arriving.opacity < 1.0);
        QVERIFY(qAbs(leaving.opacity + arriving.opacity - 1.0) < 1e-9);
        fixture.advance(4000);
        QVERIFY(!fixture.state(row.first).focusRing.enabled);
        QVERIFY(fixture.state(row.second).focusRing.enabled);
        QCOMPARE(fixture.state(row.second).focusRing.opacity, 1.0);
        VERIFY_INVARIANTS(fixture);
    }

    void delayedKeepsTheRingOnTheLeavingWindowUntilTheMoveEnds()
    {
        NativeWorkspaces row(ringConfig(Config::FocusRingTransition::Delayed));
        Fixture &fixture = row.fixture;
        fixture.perform(QStringLiteral("focus-workspace-down"));
        for (const qint64 step : {1, 50, 50}) {
            fixture.advance(step);
            QVERIFY(fixture.state(row.first).focusRing.enabled);
            QCOMPARE(fixture.state(row.first).focusRing.opacity, 1.0);
            QCOMPARE(fixture.state(row.second).focusRing.opacity, 0.0);
        }
        fixture.advance(4000);
        QVERIFY(!fixture.state(row.first).focusRing.enabled);
        QVERIFY(fixture.state(row.second).focusRing.enabled);
        QCOMPARE(fixture.state(row.second).focusRing.opacity, 1.0);
        VERIFY_INVARIANTS(fixture);
    }

    void tabIndicatorsFollowTheVisibleNativeDesktop()
    {
        Config::Config config = animatedConfig();
        config.layout.defaultColumnDisplay = Config::ColumnDisplay::Tabbed;
        Fixture fixture(config);
        fixture.engine().setNativeDesktopPresentation(true);
        const auto tabs = addTabs(fixture, 2);
        fixture.advance(4000);
        const auto tab = tabs.last();
        const QList<QRectF> rects = fixture.state(tab).tabBar.tabRects;
        QVERIFY(fixture.state(tab).tabBar.visible);
        fixture.perform(QStringLiteral("focus-workspace-down"));
        fixture.advance(4000);
        QCOMPARE(fixture.state(tab).tabBar.tabRects, rects);
        QVERIFY(!fixture.state(tab).tabBar.visible);
        fixture.perform(QStringLiteral("focus-workspace-up"));
        fixture.advance(4000);
        QCOMPARE(fixture.state(tab).tabBar.tabRects, rects);
        QVERIFY(fixture.state(tab).tabBar.visible);
        VERIFY_INVARIANTS(fixture);
    }

    void floatingFrameFeedbackUsesTheNativeDesktopOrigin()
    {
        Fixture fixture;
        fixture.engine().setNativeDesktopPresentation(true);
        fixture.add();
        fixture.perform(QStringLiteral("focus-workspace-down"));
        const auto floating = fixture.add();
        fixture.perform(QStringLiteral("toggle-window-floating"));
        fixture.perform(QStringLiteral("focus-workspace-up"));
        fixture.advance(4000);
        const QRectF requested(200, 150, 400, 300);
        fixture.engine().setFloatingFrame(floating, requested);
        fixture.settle();
        QCOMPARE(fixture.state(floating).targetFrame, requested);
        QVERIFY(!fixture.state(floating).visible);
        fixture.perform(QStringLiteral("focus-workspace-down"));
        fixture.advance(4000);
        QCOMPARE(fixture.state(floating).renderFrame, requested);
        VERIFY_INVARIANTS(fixture);
    }

    void workspaceGestureKeepsItsMotionAndSettlingAnimation_data()
    {
        QTest::addColumn<bool>("touchpad");
        QTest::newRow("touchpad") << true;
        QTest::newRow("touchscreen") << false;
    }

    void workspaceGestureKeepsItsMotionAndSettlingAnimation()
    {
        QFETCH(bool, touchpad);
        Fixture fixture(animatedConfig());
        fixture.engine().setNativeDesktopPresentation(true);
        const auto id = fixture.add();
        fixture.advance(4000);
        const QRectF local = fixture.frame(id);
        fixture.engine().beginWorkspaceSwipe(QStringLiteral("DP-1"), touchpad);
        fixture.engine().updateWorkspaceSwipe(120.0, 4001, touchpad);
        QVERIFY(fixture.state(id).renderFrame.y() != local.y());
        QVERIFY(fixture.state(id).visible);
        fixture.advance(200);
        fixture.engine().endWorkspaceSwipe(touchpad);
        QVERIFY(fixture.state(id).renderFrame.y() != fixture.state(id).targetFrame.y());
        fixture.advance(4000);
        QCOMPARE(fixture.state(id).renderFrame, local);
        QCOMPARE(fixture.state(id).targetFrame, local);
        VERIFY_INVARIANTS(fixture);
    }

    void swipeAfterDesktopSwitchStartsAtTheVisibleWorkspace()
    {
        NativeWorkspaces row;
        Fixture &fixture = row.fixture;
        const auto id = row.second;
        fixture.perform(QStringLiteral("focus-workspace-down"));
        fixture.advance(4000);
        const QRectF frame = fixture.state(id).renderFrame;
        fixture.engine().beginWorkspaceSwipe(QStringLiteral("DP-1"), true);
        QCOMPARE(fixture.state(id).renderFrame, frame);
        fixture.engine().updateWorkspaceSwipe(-60.0, fixture.elapsed() + 1, true);
        QVERIFY(fixture.state(id).renderFrame.y() > frame.y());
        fixture.engine().endWorkspaceSwipe(true);
        fixture.advance(4000);
        VERIFY_INVARIANTS(fixture);
    }

    void dragAfterDesktopSwitchTargetsTheVisibleWorkspace()
    {
        NativeWorkspaces row;
        Fixture &fixture = row.fixture;
        const auto id = row.second;
        const auto workspace = fixture.state(id).workspace;
        fixture.perform(QStringLiteral("focus-workspace-down"));
        fixture.advance(4000);
        const QPointF start = fixture.frame(id).center();
        QVERIFY(fixture.engine().beginWindowDrag(id, start));
        fixture.engine().updateWindowDrag(start + QPointF(300, 0), QStringLiteral("DP-1"));
        QCOMPARE(fixture.engine().movingWindow(), std::optional(id));
        fixture.engine().endWindowDrag();
        fixture.settle();
        QCOMPARE(fixture.state(id).workspace, workspace);
        VERIFY_INVARIANTS(fixture);
    }

    void overviewKeepsInactiveWindowsInTheirLocalFrame()
    {
        Fixture fixture(animatedConfig());
        fixture.engine().setNativeDesktopPresentation(true);
        const auto id = fixture.add();
        fixture.advance(4000);
        fixture.perform(QStringLiteral("focus-workspace-down"));
        fixture.advance(4000);
        fixture.engine().setOverviewOpen(true);
        QCOMPARE(fixture.state(id).renderFrame.y(), 16.0);
        QCOMPARE(fixture.state(id).targetFrame.y(), 16.0);
        fixture.engine().setOverviewOpen(false);
        QCOMPARE(fixture.state(id).renderFrame.y(), 16.0);
        VERIFY_INVARIANTS(fixture);
    }

    void overviewAfterDesktopSwitchStartsAtTheVisibleWorkspace_data()
    {
        QTest::addColumn<QString>("action");
        QTest::newRow("kde") << QString();
        QTest::newRow("open-overview") << QStringLiteral("open-overview");
        QTest::newRow("toggle-overview") << QStringLiteral("toggle-overview");
    }

    void overviewAfterDesktopSwitchStartsAtTheVisibleWorkspace()
    {
        QFETCH(QString, action);
        NativeWorkspaces row;
        Fixture &fixture = row.fixture;
        const auto id = row.second;
        fixture.perform(QStringLiteral("focus-workspace-down"));
        fixture.advance(4000);
        const QRectF frame = fixture.state(id).renderFrame;
        if (action.isEmpty()) {
            fixture.engine().setOverviewOpen(true);
        } else {
            QVERIFY(fixture.perform(action).ok);
        }
        QCOMPARE(fixture.state(id).renderFrame, frame);
        QCOMPARE(fixture.engine().outputStates().first().transitionProgress, 1.0);
        fixture.engine().setOverviewOpen(false);
        VERIFY_INVARIANTS(fixture);
    }
};

QTEST_GUILESS_MAIN(TestLayoutNativeDesktops)
#include "test_layout_native_desktops.moc"
