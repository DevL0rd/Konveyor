#include "touchrig.h"

namespace
{

Config::Config touchpadConfig(const std::function<void(Config::MultiTouch &)> &edit)
{
    Config::Config config = wideColumns();
    edit(config.gestures.touchpad);
    return config;
}

Config::Config touchscreenConfig(const std::function<void(Config::MultiTouch &)> &edit)
{
    Config::Config config = wideColumns();
    edit(config.gestures.touchscreen);
    return config;
}

}

class TestLayoutGestureRouterSettings : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void aThreeFingerSwipeNeedsAtLeastOneSwipeDirectionEnabled()
    {
        Rig rig(touchpadConfig([](Config::MultiTouch &touch) {
            touch.horizontalSwipe = Config::HorizontalSwipe::Off;
            touch.verticalSwipe = Config::VerticalSwipe::Off;
            touch.windowSwipeFingers = 5;
        }));
        QVERIFY(!rig.router.touchpadSwipeBegin(3, Output));
        QVERIFY(!rig.router.touchpadSwipeUpdate(QPointF(200, 0), 10));
        QVERIFY(!rig.router.touchpadSwipeEnd());
    }

    void withHorizontalSwipeOffOnlyTheVerticalDirectionIsTaken()
    {
        Rig rig(touchpadConfig([](Config::MultiTouch &touch) { touch.horizontalSwipe = Config::HorizontalSwipe::Off; }));
        rig.threeColumnsFocusedFirst();
        QVERIFY(rig.router.touchpadSwipeBegin(3, Output));
        QVERIFY(!rig.router.touchpadSwipeUpdate(QPointF(200, 0), 10));
        QVERIFY(!rig.router.touchpadSwipeUpdate(QPointF(0, 200), 20));
        QVERIFY(!rig.router.touchpadSwipeEnd());

        QVERIFY(rig.router.touchpadSwipeBegin(3, Output));
        QVERIFY(rig.router.touchpadSwipeUpdate(QPointF(0, 200), 30));
        QVERIFY(rig.router.touchpadSwipeEnd());
    }

    void withVerticalSwipeOffOnlyTheHorizontalDirectionIsTaken()
    {
        Rig rig(touchpadConfig([](Config::MultiTouch &touch) { touch.verticalSwipe = Config::VerticalSwipe::Off; }));
        rig.threeColumnsFocusedFirst();
        QVERIFY(rig.router.touchpadSwipeBegin(3, Output));
        QVERIFY(!rig.router.touchpadSwipeUpdate(QPointF(0, 200), 10));
        QVERIFY(!rig.router.touchpadSwipeEnd());

        QVERIFY(rig.router.touchpadSwipeBegin(3, Output));
        QVERIFY(rig.router.touchpadSwipeUpdate(QPointF(200, 0), 20));
        QVERIFY(rig.router.touchpadSwipeEnd());
    }

    void aWindowSwipeWithHorizontalOffTakesOnlyVerticalMotion()
    {
        Rig rig(touchpadConfig([](Config::MultiTouch &touch) { touch.windowHorizontalSwipe = Config::WindowHorizontalSwipe::Off; }));
        rig.threeColumnsFocusedFirst();
        QVERIFY(rig.router.touchpadSwipeBegin(4, Output));
        QVERIFY(!rig.router.touchpadSwipeUpdate(QPointF(200, 0), 10));
        QVERIFY(!rig.router.touchpadSwipeEnd());

        QVERIFY(rig.router.touchpadSwipeBegin(4, Output));
        QVERIFY(rig.router.touchpadSwipeUpdate(QPointF(0, 200), 20));
        QVERIFY(rig.router.touchpadSwipeEnd());
    }

    void aWindowSwipeWithVerticalOffTakesOnlyHorizontalMotion()
    {
        Rig rig(touchpadConfig([](Config::MultiTouch &touch) { touch.windowVerticalSwipe = Config::WindowVerticalSwipe::Off; }));
        rig.threeColumnsFocusedFirst();
        QVERIFY(rig.router.touchpadSwipeBegin(4, Output));
        QVERIFY(!rig.router.touchpadSwipeUpdate(QPointF(0, 200), 10));
        QVERIFY(!rig.router.touchpadSwipeEnd());

        QVERIFY(rig.router.touchpadSwipeBegin(4, Output));
        QVERIFY(rig.router.touchpadSwipeUpdate(QPointF(200, 0), 20));
        QVERIFY(rig.router.touchpadSwipeEnd());
    }

    void aWindowSwipeWithBothDirectionsOffIsNotTaken()
    {
        Rig rig(touchpadConfig([](Config::MultiTouch &touch) {
            touch.windowHorizontalSwipe = Config::WindowHorizontalSwipe::Off;
            touch.windowVerticalSwipe = Config::WindowVerticalSwipe::Off;
        }));
        QVERIFY(!rig.router.touchpadSwipeBegin(4, Output));
    }

    void aPinchEndDoesNotEndAnActiveSwipe()
    {
        Rig rig;
        rig.threeColumnsFocusedFirst();
        QVERIFY(rig.router.touchpadSwipeBegin(3, Output));
        QVERIFY(rig.router.touchpadSwipeUpdate(QPointF(200, 0), 10));
        QVERIFY(!rig.router.touchpadPinchEnd());
        QVERIFY(!rig.router.touchpadPinchUpdate(1.2));
        QVERIFY(rig.router.touchpadSwipeEnd());
    }

    void aPinchWithTheWrongFingerCountOrPinchOffIsNotTaken()
    {
        Rig wrongCount;
        QVERIFY(!wrongCount.router.touchpadPinchBegin(3));
        Rig off(touchpadConfig([](Config::MultiTouch &touch) { touch.pinch = Config::PinchAction::Off; }));
        QVERIFY(!off.router.touchpadPinchBegin(4));
        Rig disabled(touchpadConfig([](Config::MultiTouch &touch) { touch.enabled = false; }));
        QVERIFY(!disabled.router.touchpadPinchBegin(4));
        QVERIFY(!disabled.router.touchpadSwipeBegin(3, Output));
    }

    void aTouchscreenWindowSwipeUpIsConsumedWhileTheFingersMove()
    {
        Rig rig;
        rig.threeColumnsFocusedFirst();
        const QList<QPointF> start = rig.fourFingersDown();
        bool consumed = true;
        for (int step = 1; step <= 6; ++step) {
            for (qint32 id = 0; id < 4; ++id) {
                consumed = rig.router.touchMotion(id, start[id] + QPointF(0, -60.0 * step), step * 16) && consumed;
            }
        }
        QVERIFY(consumed);
        for (qint32 id = 0; id < 4; ++id) {
            QVERIFY(rig.router.touchUp(id, 500));
        }
        QCOMPARE(rig.router.touchPointCount(), 0);
    }

    void aTouchscreenSwipeIsNotDecidedWhenOnlyPinchAndTapAreEnabled()
    {
        Rig rig(touchscreenConfig([](Config::MultiTouch &touch) {
            touch.horizontalSwipe = Config::HorizontalSwipe::Off;
            touch.verticalSwipe = Config::VerticalSwipe::Off;
            touch.swipeFingers = 3;
            touch.pinchFingers = 4;
            touch.windowHorizontalSwipe = Config::WindowHorizontalSwipe::Off;
            touch.windowVerticalSwipe = Config::WindowVerticalSwipe::Off;
        }));
        const QList<QPointF> start = rig.fourFingersDown();
        for (qint32 id = 0; id < 4; ++id) {
            QVERIFY(rig.router.touchMotion(id, start[id] + QPointF(30, 0), 16));
        }
        for (qint32 id = 0; id < 4; ++id) {
            rig.router.touchUp(id, 100);
        }
        QCOMPARE(rig.router.touchPointCount(), 0);
    }

    void fingersStartingOnTheSamePointCannotStartAPinchByMovingApart()
    {
        Rig rig;
        for (qint32 id = 0; id < 3; ++id) {
            rig.router.touchDown(id, QPointF(500, 500), 0, Output, Layout::TouchScope::All);
        }
        QVERIFY(rig.router.touchDown(3, QPointF(500, 500), 0, Output, Layout::TouchScope::All));
        for (qint32 id = 0; id < 4; ++id) {
            QVERIFY(rig.router.touchMotion(id, QPointF(500, 500) + QPointF(id * 8.0, 0), 16));
        }
        QVERIFY(rig.zoom.begins.isEmpty());
        for (qint32 id = 0; id < 4; ++id) {
            rig.router.touchUp(id, 100);
        }
    }

    void aTouchscreenTapWorksWithEverySwipeAndPinchOff()
    {
        Rig rig(touchscreenConfig([](Config::MultiTouch &touch) {
            touch.horizontalSwipe = Config::HorizontalSwipe::Off;
            touch.verticalSwipe = Config::VerticalSwipe::Off;
            touch.pinch = Config::PinchAction::Off;
            touch.windowHorizontalSwipe = Config::WindowHorizontalSwipe::Off;
            touch.windowVerticalSwipe = Config::WindowVerticalSwipe::Off;
        }));
        for (qint32 id = 0; id < 2; ++id) {
            rig.router.touchDown(id, QPointF(100.0 + id * 40.0, 500.0), 0, Output, Layout::TouchScope::All);
        }
        QVERIFY(rig.router.touchDown(2, QPointF(180, 500), 0, Output, Layout::TouchScope::All));
        for (qint32 id = 0; id < 3; ++id) {
            rig.router.touchUp(id, 50);
        }
        QCOMPARE(rig.router.touchPointCount(), 0);
    }

    void aLongPressNeedsTheTouchscreenAndTheOptionEnabled()
    {
        Rig on;
        on.router.touchDown(0, QPointF(300, 300), 0, Output, Layout::TouchScope::All);
        QVERIFY(on.router.isLongPress(10000));
        Rig off(touchscreenConfig([](Config::MultiTouch &touch) { touch.longPressToMove = false; }));
        off.router.touchDown(0, QPointF(300, 300), 0, Output, Layout::TouchScope::All);
        QVERIFY(!off.router.isLongPress(10000));
        Rig disabled(touchscreenConfig([](Config::MultiTouch &touch) { touch.enabled = false; }));
        disabled.router.touchDown(0, QPointF(300, 300), 0, Output, Layout::TouchScope::All);
        QVERIFY(!disabled.router.isLongPress(10000));
    }

    void aTouchscreenWithEverySwipeOffAndNoTapIgnoresTheFingers()
    {
        Rig rig(touchscreenConfig([](Config::MultiTouch &touch) {
            touch.horizontalSwipe = Config::HorizontalSwipe::Off;
            touch.verticalSwipe = Config::VerticalSwipe::Off;
            touch.pinch = Config::PinchAction::Off;
            touch.windowHorizontalSwipe = Config::WindowHorizontalSwipe::Off;
            touch.windowVerticalSwipe = Config::WindowVerticalSwipe::Off;
            touch.threeFingerTap = Config::TapAction::Off;
            touch.fourFingerTap = Config::TapAction::Off;
        }));
        for (qint32 id = 0; id < 4; ++id) {
            QVERIFY(!rig.router.touchDown(id, QPointF(100.0 + id * 40.0, 500.0), 0, Output, Layout::TouchScope::All));
        }
    }
};

QTEST_MAIN(TestLayoutGestureRouterSettings)

#include "test_layout_gesturerouter_settings.moc"
