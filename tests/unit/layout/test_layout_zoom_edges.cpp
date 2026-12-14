#include "zoomrig.h"

#include <QTest>

#include <stdexcept>

class TestLayoutZoomEdges : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void aWheelStepBelowOneIsRefusedWithoutTheMagnifierWhenZoomingFurtherOut()
    {
        ZoomSettings settings = instant();
        settings.magnifier = false;
        Rig rig(settings);
        rig.openOverviewCamera();
        QVERIFY_THROWS_EXCEPTION(
            std::invalid_argument, rig.model.wheel(-120, rig.focus, KdeState {1.0, false, 1.0, 180ms}, rig.at(20ms), rig.at(20ms)));
    }

    void pinchingWithoutTheMagnifierEmitsNoMagnifierTargets()
    {
        ZoomSettings settings = instant();
        settings.magnifier = false;
        Rig rig(settings);
        rig.model.beginDirect(ZoomDevice::TouchpadPinch, rig.focus, kdeState(), rig.at(0ms));
        rig.model.pinchTo(2.0, rig.focus, rig.at(10ms));
        QVERIFY(rig.model.takeMagnifierTargets().empty());
        QVERIFY(rig.model.state().u > 0.0);
        QCOMPARE(rig.model.state().phase, ZoomPhase::Direct);
    }

    void scrollingAndEndingBeforeTheLimitsAreKnownWaitsForTheFirstEvaluation()
    {
        ManualClock clock {Duration::zero()};
        ZoomModel model(clock, instant());
        const ZoomFocus focus {Output, QPointF(960, 540)};
        model.setFocus(focus);
        model.beginDirect(ZoomDevice::TouchpadScroll, focus, kdeState(), Duration::zero());
        model.scrollBy(-50.0, Duration(10ms));
        model.endDirect(Duration(20ms));
        QCOMPARE(model.state().phase, ZoomPhase::Direct);
        QCOMPARE(model.state().u, 0.0);
        QVERIFY(!model.limits().has_value());
        model.evaluate(Duration(30ms), {makeStack()});
        QVERIFY(model.limits().has_value());
        QCOMPARE(model.state().phase, ZoomPhase::Rest);
        QCOMPARE(model.state().u, 0.0);
    }

    void deferredZoomingWithoutAFocusedOutputFailsLoudly()
    {
        ManualClock clock {Duration::zero()};
        ZoomModel model(clock, instant());
        model.beginDirect(ZoomDevice::TouchpadScroll, ZoomFocus {}, kdeState(), Duration::zero());
        model.scrollBy(-50.0, Duration(10ms));
        QVERIFY_THROWS_EXCEPTION(std::logic_error, model.evaluate(Duration(20ms), {makeStack()}));
    }

    void changingTheSettingsWhileSettlingRestartsTheSpringTowardsTheSameTarget()
    {
        Rig rig(ZoomSettings {});
        rig.model.zoomTo(ZoomTarget::Overview, rig.at(0ms));
        rig.evaluate(16ms);
        QCOMPARE(rig.model.state().phase, ZoomPhase::Settling);
        ZoomSettings changed;
        changed.touchpadSpeed = 0.008;
        rig.model.setSettings(changed, rig.at(20ms));
        QCOMPARE(rig.model.settings().touchpadSpeed, 0.008);
        QCOMPARE(rig.model.state().phase, ZoomPhase::Settling);
        QCOMPARE(rig.model.state().target, ZoomTarget::Overview);
        rig.evaluate(10000ms);
        QCOMPARE(rig.model.state().phase, ZoomPhase::Rest);
        QVERIFY(near(rig.model.state().u, rig.overviewLog()));
    }

    void aSettleEvaluatedAheadOfTheClockStillFinishesOnceTheSpringIsDone()
    {
        Rig rig(ZoomSettings {});
        rig.model.zoomTo(ZoomTarget::Overview, rig.at(0ms));
        rig.at(5000ms);
        rig.model.evaluate(Duration(6000ms), rig.stacks);
        QCOMPARE(rig.model.state().phase, ZoomPhase::Rest);
        QVERIFY(near(rig.model.state().u, rig.overviewLog()));
        QVERIFY(!rig.model.animating());
    }

    void theCameraGoalOfAnOutputWithoutACameraFailsLoudly()
    {
        Rig rig;
        rig.openOverviewCamera();
        QVERIFY_THROWS_EXCEPTION(std::logic_error, rig.model.cameraGoal(QStringLiteral("other")));
    }

    void followingSetsTheCameraGoalAndPanningOrFollowingOutsideTheOverviewIsIgnored()
    {
        Rig rig;
        const QPointF resting = rig.model.frame(Output)->camera;
        rig.model.pan(Output, QPointF(100, 100), rig.at(0ms));
        rig.model.follow(Output, QPointF(1500, 1200));
        rig.evaluate(16ms);
        QCOMPARE(rig.model.frame(Output)->camera, resting);
        QVERIFY(!rig.model.animating());

        rig.openOverviewCamera();
        rig.model.pan(QStringLiteral("other"), QPointF(100, 100), rig.at(40ms));
        rig.model.follow(QStringLiteral("other"), QPointF(1, 1));
        QVERIFY(!rig.model.animating());
        rig.model.follow(Output, QPointF(1500, 1200));
        QCOMPARE(rig.model.cameraGoal(Output), QPointF(1500, 1200));
    }
};

QTEST_APPLESS_MAIN(TestLayoutZoomEdges)
#include "test_layout_zoom_edges.moc"
