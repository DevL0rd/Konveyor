#include "../anim/manualclock.h"
#include "layout/monitor/workspacetransition.h"

#include <QTest>

using namespace std::chrono_literals;
using Konveyor::Anim::Animation;
using Konveyor::Anim::Curve;
using Konveyor::Anim::Duration;
using Konveyor::Anim::ManualClock;
using Konveyor::Config::EasingCurve;
using namespace Konveyor::Layout;

class TestLayoutWorkspaceTransition : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void anEmptyTransitionRestsAtTheFirstWorkspaceAndIgnoresOffsets()
    {
        WorkspaceTransition transition;
        QCOMPARE(transition.currentIndex(), 0.0);
        QCOMPARE(transition.targetIndex(), 0.0);
        QVERIFY(!transition.isAnimating());
        QVERIFY(!transition.isRunning());
        QVERIFY(!transition.isGesture());
        QVERIFY(!transition.swipe());
        QVERIFY(!transition.animation());
        transition.offset(3);
        QCOMPARE(transition.currentIndex(), 0.0);
        QCOMPARE(transition.targetIndex(), 0.0);
    }

    void anAnimatedTransitionRunsUntilItsAnimationFinishes()
    {
        ManualClock clock {Duration::zero()};
        WorkspaceTransition transition
            = WorkspaceTransition::withAnimation(Animation::ease(clock, 0.0, 2.0, 0.0, 1000ms, Curve(EasingCurve::Linear)), true);
        QVERIFY(transition.isGesture());
        QVERIFY(transition.isAnimating());
        QVERIFY(transition.isRunning());
        QVERIFY(!transition.swipe());
        QVERIFY(transition.animation());
        QCOMPARE(transition.currentIndex(), 0.0);
        QCOMPARE(transition.targetIndex(), 2.0);
        clock.setRawNow(Duration(500ms));
        QCOMPARE(transition.currentIndex(), 1.0);
        transition.offset(-1);
        QCOMPARE(transition.targetIndex(), 1.0);
        QCOMPARE(transition.currentIndex(), 0.0);
        clock.setRawNow(Duration(2000ms));
        QVERIFY(!transition.isRunning());
        QVERIFY(transition.isAnimating());
        QCOMPARE(transition.currentIndex(), 1.0);
    }

    void aPlainAnimationIsNotAGesture()
    {
        ManualClock clock {Duration::zero()};
        const WorkspaceTransition transition
            = WorkspaceTransition::withAnimation(Animation::ease(clock, 1.0, 0.0, 0.0, 200ms, Curve(EasingCurve::Linear)));
        QVERIFY(!transition.isGesture());
    }

    void aSwipeReportsItsCurrentIndexForBothAndShiftsWithOffsets()
    {
        WorkspaceSwipe swipe;
        swipe.centerIndex = 2;
        swipe.startIndex = 2.0;
        swipe.currentIndex = 2.4;
        WorkspaceTransition transition = WorkspaceTransition::withSwipe(swipe);
        QVERIFY(transition.isGesture());
        QVERIFY(transition.isRunning());
        QVERIFY(!transition.isAnimating());
        QVERIFY(transition.swipe());
        QVERIFY(!transition.animation());
        QCOMPARE(transition.currentIndex(), 2.4);
        QCOMPARE(transition.targetIndex(), 2.4);
        transition.offset(2);
        QCOMPARE(transition.swipe()->centerIndex, std::size_t(4));
        QCOMPARE(transition.swipe()->startIndex, 4.0);
        QCOMPARE(transition.currentIndex(), 4.4);
        transition.offset(-3);
        QCOMPARE(transition.swipe()->centerIndex, std::size_t(1));
        QCOMPARE(transition.swipe()->startIndex, 1.0);
        QCOMPARE(transition.targetIndex(), 1.4);
    }

    void aSwipeCanReachOnlyTheNeighboursOfItsCentre()
    {
        WorkspaceSwipe swipe;
        swipe.centerIndex = 0;
        QCOMPARE(swipe.positionRange(5), std::make_pair(0.0, 1.0));
        swipe.centerIndex = 2;
        QCOMPARE(swipe.positionRange(5), std::make_pair(1.0, 3.0));
        swipe.centerIndex = 4;
        QCOMPARE(swipe.positionRange(5), std::make_pair(3.0, 4.0));
        swipe.centerIndex = 0;
        QCOMPARE(swipe.positionRange(1), std::make_pair(0.0, 0.0));
    }
};

QTEST_APPLESS_MAIN(TestLayoutWorkspaceTransition)
#include "test_layout_workspacetransition.moc"
