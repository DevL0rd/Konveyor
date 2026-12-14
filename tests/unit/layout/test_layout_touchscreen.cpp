#include "touchrig.h"

class TestLayoutTouchscreen : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void touchscreenThreeFingerSwipeScrollsTheRow()
    {
        Rig rig;
        const auto first = rig.threeColumnsFocusedFirst();

        QVERIFY(!rig.router.touchDown(0, QPointF(100, 500), 0, Output, Layout::TouchScope::All));
        QVERIFY(!rig.router.touchDown(1, QPointF(140, 500), 0, Output, Layout::TouchScope::All));
        QVERIFY(rig.router.touchDown(2, QPointF(180, 500), 0, Output, Layout::TouchScope::All));
        QVERIFY(rig.router.isTouchGestureActive());
        for (int step = 1; step <= 10; ++step) {
            rig.moveTouches(QPointF(-150.0, 0.0), step * 10);
        }
        QVERIFY(rig.router.touchUp(2, 1000));
        QVERIFY(!rig.router.isTouchGestureActive());
        QVERIFY(rig.router.touchUp(1, 1000));
        QVERIFY(rig.router.touchUp(0, 1000));
        rig.fixture.settle();
        QVERIFY(rig.fixture.focused() != first);
        VERIFY_INVARIANTS(rig.fixture);
    }

    void staleTouchesAreClearedForANewSequence()
    {
        Rig rig;
        rig.fixture.add();
        rig.router.touchDown(7, QPointF(100, 100), 0, Output, Layout::TouchScope::All);
        rig.router.touchDown(8, QPointF(140, 100), 0, Output, Layout::TouchScope::All);
        QCOMPARE(rig.router.touchPointCount(), 2);
        QVERIFY(!rig.router.resetTouches());
        QCOMPARE(rig.router.touchPointCount(), 0);
        rig.threeFingerTouch(QPointF(100, 500));
        QVERIFY(rig.router.isTouchGestureActive());
    }

    void touchscreenSingleFingerIsForApps()
    {
        Rig rig;
        rig.fixture.add();
        QVERIFY(!rig.router.touchDown(0, QPointF(100, 100), 0, Output, Layout::TouchScope::All));
        QVERIFY(!rig.router.touchMotion(0, QPointF(300, 100), 10));
        QVERIFY(!rig.router.touchUp(0, 1000));
        QCOMPARE(rig.router.lastTouchPosition(), std::optional(QPointF(300, 100)));
    }

    void touchscreenFourFingerPinchFeedsTheZoomFromItsOwnStart()
    {
        Rig rig;
        rig.fixture.add();
        const QList<QPointF> start = rig.fourFingersDown();
        const QPointF center(500, 500);
        auto spreadTo = [&](double factor, qint64 time) {
            for (qint32 id = 0; id < 4; ++id) {
                rig.router.touchMotion(id, center + (start[id] - center) * factor, time);
            }
        };
        spreadTo(0.95, 10);
        QVERIFY(rig.zoom.begins.isEmpty());
        spreadTo(0.5, 20);
        QCOMPARE(rig.zoom.begins.size(), 1);
        QCOMPARE(rig.zoom.begins.first().device, Layout::GestureDevice::Touchscreen);
        QCOMPARE(rig.zoom.begins.first().output, Output);
        QVERIFY(!rig.zoom.scales.isEmpty());
        const double middle = rig.zoom.scales.last();
        QVERIFY(middle < 1.0);
        spreadTo(0.25, 30);
        QVERIFY(qAbs(rig.zoom.scales.last() - middle * 0.5) < 1e-6);
        QCOMPARE(*rig.zoom.lastFocus, center);
        rig.router.touchCancel();
        QCOMPARE(rig.zoom.ends, 1);
        QVERIFY(!rig.router.isTouchGestureActive());
    }

    void touchscreenPinchKeepsItsScaleWhenAFingerLands()
    {
        Rig rig;
        rig.fixture.add();
        const QList<QPointF> start = rig.fourFingersDown();
        const QPointF center(500, 500);
        for (qint32 id = 0; id < 4; ++id) {
            rig.router.touchMotion(id, center + (start[id] - center) * 0.6, 10);
        }
        for (qint32 id = 0; id < 4; ++id) {
            rig.router.touchMotion(id, center + (start[id] - center) * 0.3, 20);
        }
        const double before = rig.zoom.scales.last();
        rig.router.touchDown(4, center, 30, Output, Layout::TouchScope::All);
        for (qint32 id = 0; id < 4; ++id) {
            rig.router.touchMotion(id, center + (start[id] - center) * 0.3, 40);
        }
        QVERIFY(qAbs(rig.zoom.scales.last() - before) < 1e-6);
        rig.router.touchCancel();
    }

    void longPressNeedsTheFingerHeldStillFirst()
    {
        Rig rig;
        rig.router.touchDown(0, QPointF(100, 100), 1000, Output, Layout::TouchScope::All);
        QVERIFY(!rig.router.isLongPress(1200));
        QVERIFY(rig.router.isLongPress(1600));
        rig.router.touchMotion(0, QPointF(140, 100), 1650);
        QVERIFY(rig.router.hasFirstTouchMoved());
        QVERIFY(rig.router.isLongPress(1700));
        rig.router.touchUp(0, 1000);

        rig.router.touchDown(0, QPointF(100, 100), 3000, Output, Layout::TouchScope::All);
        rig.router.touchMotion(0, QPointF(160, 100), 3100);
        QVERIFY(!rig.router.isLongPress(3800));
        rig.router.touchUp(0, 1000);

        Config::Config off = wideColumns();
        off.gestures.touchscreen.longPressToMove = false;
        Rig disabled(off);
        disabled.router.touchDown(0, QPointF(100, 100), 0, Output, Layout::TouchScope::All);
        QVERIFY(!disabled.router.isLongPress(2000));
    }

    void disabledTouchscreenIgnoresEverything()
    {
        Config::Config config = wideColumns();
        config.gestures.touchscreen.enabled = false;
        Rig rig(config);
        rig.fixture.add();
        rig.threeFingerTouch(QPointF(100, 500));
        QVERIFY(!rig.router.isTouchGestureActive());
    }
};

QTEST_GUILESS_MAIN(TestLayoutTouchscreen)
#include "test_layout_touchscreen.moc"
