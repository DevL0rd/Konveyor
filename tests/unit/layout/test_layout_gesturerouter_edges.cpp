#include "touchrig.h"

class TestLayoutGestureRouterEdges : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void aTapTrackerIgnoresMotionAndReleasesOfFingersItNeverSaw()
    {
        Layout::TapTracker tracker(5.0);
        tracker.down(1, QPointF(10, 10), 0);
        tracker.motion(99, QPointF(500, 500));
        QCOMPARE(tracker.up(99, 10), std::nullopt);
        QCOMPARE(tracker.up(1, 20), std::optional<int>(1));
    }

    void pinchUpdatesAndEndsWithoutAGestureAreNotTaken()
    {
        Rig rig;
        QVERIFY(!rig.router.touchpadPinchUpdate(1.2));
        QVERIFY(!rig.router.touchpadPinchEnd());
        QVERIFY(!rig.router.touchpadSwipeEnd());
        QVERIFY(rig.zoom.scales.isEmpty());
        QCOMPARE(rig.zoom.ends, 0);
    }

    void aPinchIsNotTakenWhileTheZoomIsDisabled()
    {
        Rig rig;
        rig.zoom.enabled = false;
        QVERIFY(!rig.router.touchpadPinchBegin(4));
        QVERIFY(rig.zoom.begins.isEmpty());
    }

    void removingTheZoomSinkMidPinchEndsTheGestureQuietly()
    {
        Rig rig;
        QVERIFY(rig.router.touchpadPinchBegin(4));
        rig.router.setZoomSink(nullptr);
        QVERIFY(rig.router.touchpadPinchUpdate(1.4));
        QVERIFY(rig.zoom.scales.isEmpty());
        QVERIFY(rig.router.touchpadPinchEnd());
        QCOMPARE(rig.zoom.ends, 0);
    }

    void aPinchWithoutAZoomSinkIsNotTaken()
    {
        Rig rig;
        rig.router.setZoomSink(nullptr);
        QVERIFY(!rig.router.touchpadPinchBegin(4));
        QVERIFY(!rig.router.touchpadPinchBegin(4));
    }

    void touchMotionOfAnUnknownFingerIsNotTaken()
    {
        Rig rig;
        QVERIFY(!rig.router.touchMotion(7, QPointF(100, 100), 10));
        QCOMPARE(rig.router.touchPointCount(), 0);
    }
};

QTEST_GUILESS_MAIN(TestLayoutGestureRouterEdges)
#include "test_layout_gesturerouter_edges.moc"
