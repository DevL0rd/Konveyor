#include "zoomrig.h"

#include <QTest>

#include <stdexcept>

class TestLayoutZoomModel : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void settingsComeFromTheConfig()
    {
        Konveyor::Config::Config config;
        config.zoom.magnifier = false;
        config.zoom.touchpadSpeed = 0.01;
        config.animations.enabled = true;
        config.animations.reduceMotion = false;
        const ZoomSettings settings = zoomSettingsFrom(config);
        QVERIFY(!settings.magnifier);
        QCOMPARE(settings.touchpadSpeed, 0.01);
        QVERIFY(settings.animate);
        config.animations.reduceMotion = true;
        QVERIFY(!zoomSettingsFrom(config).animate);
    }

    void aFreshModelRestsAtTheWorkspaceAlignedToTheActiveRow()
    {
        Rig rig;
        rig.evaluate(0ms);
        QVERIFY(!rig.model.isActive());
        QCOMPARE(rig.model.state().phase, ZoomPhase::Rest);
        const std::optional<ZoomFrame> frame = rig.model.frame(Output);
        QVERIFY(frame.has_value());
        QCOMPARE(frame->u, 0.0);
        QCOMPARE(frame->z, 1.0);
        QCOMPARE(frame->t, 0.0);
        QCOMPARE(frame->camera, alignedCamera(rig.stacks.first(), 1));
        QVERIFY(!rig.model.frame(QStringLiteral("other")).has_value());
    }

    void zoomingToTheOverviewRestsAtTheDerivedOverviewZoom()
    {
        Rig rig;
        rig.model.zoomTo(ZoomTarget::Overview, rig.at(0ms));
        rig.evaluate(16ms);
        const ZoomState state = rig.model.state();
        QVERIFY(near(state.u, rig.overviewLog()));
        QVERIFY(near(state.z, rig.model.limits()->overview));
        QVERIFY(near(state.t, 1.0));
        QCOMPARE(state.phase, ZoomPhase::Rest);
        QVERIFY(rig.model.isActive());
        QVERIFY(near(rig.model.frame(Output)->camera, restCamera(rig.stacks.first(), state.z, std::nullopt)));
    }

    void zoomingBackReturnsToTheWorkspaceAndGoesInactive()
    {
        Rig rig;
        rig.model.zoomTo(ZoomTarget::Overview, rig.at(0ms));
        rig.evaluate(16ms);
        rig.model.zoomTo(ZoomTarget::Workspace, rig.at(32ms));
        rig.evaluate(48ms);
        QCOMPARE(rig.model.state().u, 0.0);
        QVERIFY(!rig.model.isActive());
        QCOMPARE(rig.model.frame(Output)->camera, alignedCamera(rig.stacks.first(), 1));
        QVERIFY(!rig.model.takeLanding().has_value());
    }

    void zoomingToTheStateItAlreadyRestsInDoesNothing()
    {
        Rig rig;
        rig.model.zoomTo(ZoomTarget::Workspace, rig.at(0ms));
        QCOMPARE(rig.model.state().phase, ZoomPhase::Rest);
        rig.model.zoomTo(ZoomTarget::Overview, rig.at(1ms));
        const ZoomState first = rig.model.state();
        rig.model.zoomTo(ZoomTarget::Overview, rig.at(2ms));
        QCOMPARE(rig.model.state().u, first.u);
    }

    void aSpringSettlesOverTimeAndRestsAtTheTarget()
    {
        ZoomSettings settings;
        settings.animate = true;
        Rig rig(settings);
        rig.model.zoomTo(ZoomTarget::Overview, rig.at(0ms));
        QCOMPARE(rig.model.state().phase, ZoomPhase::Settling);
        rig.evaluate(100ms);
        const double midway = rig.model.state().u;
        QVERIFY(midway < 0.0);
        QVERIFY(midway > rig.overviewLog());
        QVERIFY(rig.model.isActive());
        rig.evaluate(5000ms);
        QCOMPARE(rig.model.state().phase, ZoomPhase::Rest);
        QVERIFY(near(rig.model.state().u, rig.overviewLog()));
        QVERIFY(near(rig.model.frame(Output)->camera, restCamera(rig.stacks.first(), rig.model.limits()->overview, std::nullopt), 1e-3));
    }

    void theCameraBlendsContinuouslyFromTheDesktopToTheOverview()
    {
        ZoomSettings settings;
        settings.animate = true;
        Rig rig(settings);
        rig.model.zoomTo(ZoomTarget::Overview, rig.at(0ms));
        QPointF previous = alignedCamera(rig.stacks.first(), 1);
        for (int ms = 8; ms <= 3000; ms += 8) {
            rig.evaluate(std::chrono::milliseconds(ms));
            const QPointF camera = rig.model.frame(Output)->camera;
            QVERIFY2(std::abs(camera.y() - previous.y()) < 80, qPrintable(QString::number(ms)));
            previous = camera;
        }
        QVERIFY(near(previous, restCamera(rig.stacks.first(), rig.model.limits()->overview, std::nullopt)));
    }

    void pinchingFollowsTheFingersRubberBandsUnderTheFloorAndStopsAtOne()
    {
        Rig rig(instant(), {makeWide()});
        rig.model.beginDirect(ZoomDevice::TouchpadPinch, rig.focus, kdeState(), rig.at(0ms));
        rig.model.pinchTo(0.5, rig.focus, rig.at(10ms));
        QVERIFY(near(rig.model.state().u, std::log(0.5)));
        QCOMPARE(rig.model.state().phase, ZoomPhase::Direct);
        rig.model.pinchTo(0.01, rig.focus, rig.at(20ms));
        QVERIFY(rig.model.state().u < rig.floorLog());
        QVERIFY(rig.model.state().u > std::log(0.01));
        rig.model.pinchTo(2.0, rig.focus, rig.at(30ms));
        QCOMPARE(rig.model.state().u, 0.0);
        QCOMPARE(rig.model.state().target, ZoomTarget::Workspace);
        QVERIFY(rig.model.takeMagnifierTargets().empty());
    }

    void pinchingApartFromTheWorkspaceRubberBandsOverOne()
    {
        Rig rig(instant(), {makeWide()});
        rig.model.beginDirect(ZoomDevice::TouchpadPinch, rig.focus, kdeState(), rig.at(0ms));
        rig.model.pinchTo(1.1, rig.focus, rig.at(10ms));
        QVERIFY(rig.model.state().u > 0.0);
        QVERIFY(rig.model.state().u < std::log(1.1));
    }

    void pinchingPastTheFloorAndReleasingSettlesToTheFloor()
    {
        Rig rig(instant(), {makeWide()});
        rig.model.beginDirect(ZoomDevice::TouchpadPinch, rig.focus, kdeState(), rig.at(0ms));
        rig.model.pinchTo(std::exp(rig.floorLog() - 0.5), rig.focus, rig.at(10ms));
        rig.model.endDirect(rig.at(20ms));
        QVERIFY(near(rig.model.state().u, rig.floorLog()));
        QCOMPARE(rig.model.state().phase, ZoomPhase::Rest);
    }

    void pinchingIsIgnoredOutsideAGesture()
    {
        Rig rig;
        rig.model.pinchTo(0.5, rig.focus, rig.at(0ms));
        rig.model.scrollBy(100, rig.at(1ms));
        QCOMPARE(rig.model.state().u, 0.0);
    }

    void releasingNearTheOverviewSnapsToItAndNearTheWorkspaceSnapsBack()
    {
        Rig toOverview;
        toOverview.model.beginDirect(ZoomDevice::TouchpadPinch, toOverview.focus, kdeState(), toOverview.at(0ms));
        toOverview.model.pinchTo(0.5, toOverview.focus, toOverview.at(10ms));
        toOverview.model.endDirect(toOverview.at(20ms));
        QCOMPARE(toOverview.model.state().target, ZoomTarget::Overview);
        QVERIFY(near(toOverview.model.state().u, toOverview.overviewLog()));

        Rig toWorkspace;
        toWorkspace.model.beginDirect(ZoomDevice::TouchpadPinch, toWorkspace.focus, kdeState(), toWorkspace.at(0ms));
        toWorkspace.model.pinchTo(0.95, toWorkspace.focus, toWorkspace.at(10ms));
        toWorkspace.model.endDirect(toWorkspace.at(20ms));
        QCOMPARE(toWorkspace.model.state().target, ZoomTarget::Workspace);
        QCOMPARE(toWorkspace.model.state().u, 0.0);
    }

    void releasingBetweenTheFloorAndTheOverviewRestsWhereItIs()
    {
        Rig rig(instant(), {makeWide()});
        const double wanted = (rig.floorLog() + rig.overviewLog()) / 2.0;
        rig.model.beginDirect(ZoomDevice::TouchpadPinch, rig.focus, kdeState(), rig.at(0ms));
        rig.model.pinchTo(std::exp(wanted), rig.focus, rig.at(10ms));
        rig.model.endDirect(rig.at(20ms));
        QCOMPARE(rig.model.state().phase, ZoomPhase::Rest);
        QCOMPARE(rig.model.state().target, ZoomTarget::Overview);
        QVERIFY(near(rig.model.state().u, wanted));
        rig.evaluate(30ms);
        QVERIFY(rig.model.isActive());
        QVERIFY(near(rig.model.state().t, 1.0));
    }

    void scrollingMovesTheZoomByTheTouchpadSpeed()
    {
        Rig rig;
        rig.model.beginDirect(ZoomDevice::TouchpadScroll, rig.focus, kdeState(), rig.at(0ms));
        rig.model.scrollBy(100, rig.at(10ms));
        QVERIFY(near(rig.model.state().u, -100 * rig.model.settings().touchpadSpeed, 1e-9));
    }

    void zoomingBackInChoosesTheLandingRowUnderThePointerAndReportsItAtRest()
    {
        Rig rig;
        rig.focus.point = QPointF(960, 1075);
        rig.model.beginDirect(ZoomDevice::TouchpadPinch, rig.focus, kdeState(), rig.at(0ms));
        rig.model.pinchTo(0.5, rig.focus, rig.at(10ms));
        rig.evaluate(10ms);
        QVERIFY(!rig.model.takeLanding().has_value());
        for (int index = 1; index <= 6; ++index) {
            rig.model.pinchTo(0.5 + index * 0.05, rig.focus, rig.at(std::chrono::milliseconds(200 + 20 * index)));
            rig.evaluate(std::chrono::milliseconds(200 + 20 * index));
            QVERIFY(!rig.model.takeLanding().has_value());
        }
        rig.model.endDirect(rig.at(340ms));
        rig.evaluate(350ms);
        QCOMPARE(rig.model.state().u, 0.0);
        QCOMPARE(rig.model.frame(Output)->camera, alignedCamera(rig.stacks.first(), 2));
        const std::optional<ReturnWorkspace> landing = rig.model.takeLanding();
        QVERIFY(landing.has_value());
        QCOMPARE(landing->output, Output);
        QCOMPARE(landing->row, 2);
        QVERIFY(!rig.model.takeLanding().has_value());
        rig.evaluate(50ms);
        QCOMPARE(rig.model.frame(Output)->camera, alignedCamera(rig.stacks.first(), 1));
    }

    void zoomingBackOutBeforeLandingCancelsIt()
    {
        Rig rig;
        rig.focus.point = QPointF(960, 1075);
        rig.model.beginDirect(ZoomDevice::TouchpadPinch, rig.focus, kdeState(), rig.at(0ms));
        for (const auto &[scale, ms] : {std::pair {0.5, 10}, {0.8, 20}, {0.4, 30}}) {
            rig.model.pinchTo(scale, rig.focus, rig.at(std::chrono::milliseconds(ms)));
            rig.evaluate(std::chrono::milliseconds(ms));
        }
        rig.model.endDirect(rig.at(40ms));
        rig.evaluate(50ms);
        rig.model.zoomTo(ZoomTarget::Workspace, rig.at(60ms));
        rig.evaluate(70ms);
        QCOMPARE(rig.model.state().u, 0.0);
        QVERIFY(!rig.model.takeLanding().has_value());
    }

    void releasingAnInwardPinchKeepsTheLandingRowItChose()
    {
        ZoomSettings settings;
        settings.animate = true;
        Rig rig(settings);
        rig.focus.point = QPointF(960, 1075);
        auto step = [&rig](double scale, int ms) {
            rig.model.pinchTo(scale, rig.focus, rig.at(std::chrono::milliseconds(ms)));
            rig.evaluate(std::chrono::milliseconds(ms));
        };
        rig.model.beginDirect(ZoomDevice::TouchpadPinch, rig.focus, kdeState(), rig.at(0ms));
        for (int index = 0; index <= 25; ++index) {
            step(1.0 - index * 0.02, 8 * index);
        }
        QList<int> rows;
        for (int index = 1; index <= 15; ++index) {
            step(0.5 + index * 0.02, 200 + 8 * index);
            QVERIFY(!rig.model.takeLanding().has_value());
        }
        rig.model.endDirect(rig.at(320ms));
        rig.evaluate(5000ms);
        const std::optional<ReturnWorkspace> landing = rig.model.takeLanding();
        QVERIFY(landing.has_value());
        QCOMPARE(landing->row, 2);
        QVERIFY(!rig.model.takeLanding().has_value());
    }

    void anExplicitLandingWinsAndStaysHeldUntilItIsTaken()
    {
        ZoomSettings settings;
        settings.animate = true;
        Rig rig(settings);
        rig.model.zoomTo(ZoomTarget::Overview, rig.at(0ms));
        rig.evaluate(5000ms);
        rig.model.setReturn({Output, 0});
        rig.model.zoomTo(ZoomTarget::Workspace, rig.at(5000ms));
        rig.evaluate(5016ms);
        QVERIFY(!rig.model.takeLanding().has_value());
        rig.evaluate(10000ms);
        QVERIFY(rig.model.isActive());
        QCOMPARE(rig.model.frame(Output)->camera, alignedCamera(rig.stacks.first(), 0));
        const std::optional<ReturnWorkspace> landing = rig.model.takeLanding();
        QVERIFY(landing.has_value());
        QCOMPARE(landing->row, 0);
        rig.evaluate(10016ms);
        QVERIFY(!rig.model.isActive());
        QCOMPARE(rig.model.frame(Output)->camera, alignedCamera(rig.stacks.first(), 1));
    }

    void anExplicitLandingOnTheActiveRowIsNeverReported()
    {
        Rig rig;
        rig.model.zoomTo(ZoomTarget::Overview, rig.at(0ms));
        rig.evaluate(16ms);
        rig.model.setReturn({Output, 1});
        rig.model.zoomTo(ZoomTarget::Workspace, rig.at(32ms));
        rig.evaluate(48ms);
        QVERIFY(!rig.model.takeLanding().has_value());
        QVERIFY(!rig.model.isActive());
    }

    void aLandingRowThatDoesNotExistFailsLoudly()
    {
        Rig rig;
        rig.model.zoomTo(ZoomTarget::Overview, rig.at(0ms));
        rig.evaluate(16ms);
        rig.model.setReturn({Output, 7});
        rig.model.zoomTo(ZoomTarget::Workspace, rig.at(32ms));
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, rig.evaluate(48ms));
    }

    void anOutputWithoutFocusReturnsToItsActiveWorkspace()
    {
        ZoomSettings settings;
        settings.animate = true;
        Rig rig(settings, {makeStack(), CanvasRig::makeStack(QStringLiteral("DP-2"), QPointF(1920, 0))});
        rig.focus.output = QStringLiteral("DP-2");
        rig.model.setFocus(rig.focus);
        rig.model.zoomTo(ZoomTarget::Overview, rig.at(0ms));
        rig.evaluate(5000ms);
        QVERIFY(rig.model.frame(Output).has_value());
        rig.model.zoomTo(ZoomTarget::Workspace, rig.at(5000ms));
        rig.evaluate(5016ms);
        QVERIFY(!rig.model.takeLanding().has_value());
        rig.evaluate(10000ms);
        QCOMPARE(rig.model.frame(Output)->camera, alignedCamera(rig.stacks.first(), 1));
    }

    void aKeyedSettleReportsItsSpan()
    {
        ZoomSettings settings;
        settings.animate = true;
        Rig rig(settings);
        QVERIFY(!rig.model.settleSpan().has_value());
        rig.model.zoomTo(ZoomTarget::Overview, rig.at(0ms));
        const std::optional<SettleSpan> span = rig.model.settleSpan();
        QVERIFY(span.has_value());
        QVERIFY(span->keyed);
        QCOMPARE(span->from, 0.0);
        QVERIFY(near(span->to, rig.overviewLog()));
        rig.evaluate(5000ms);
        QVERIFY(!rig.model.settleSpan().has_value());
    }

    void closingBackReportsAKeyedSpanDownToTheDesktop()
    {
        ZoomSettings settings;
        settings.animate = true;
        Rig rig(settings);
        rig.model.zoomTo(ZoomTarget::Overview, rig.at(0ms));
        rig.evaluate(5000ms);
        rig.model.zoomTo(ZoomTarget::Workspace, rig.at(5000ms));
        const std::optional<SettleSpan> span = rig.model.settleSpan();
        QVERIFY(span.has_value());
        QVERIFY(span->keyed);
        QVERIFY(near(span->from, rig.overviewLog()));
        QCOMPARE(span->to, 0.0);
    }

    void aSettleAfterAGestureIsNotKeyed()
    {
        ZoomSettings settings;
        settings.animate = true;
        Rig rig(settings);
        rig.model.beginDirect(ZoomDevice::TouchpadPinch, rig.focus, kdeState(), rig.at(0ms));
        rig.model.pinchTo(0.8, rig.focus, rig.at(10ms));
        rig.evaluate(16ms);
        rig.model.endDirect(rig.at(20ms));
        const std::optional<SettleSpan> span = rig.model.settleSpan();
        QVERIFY(span.has_value());
        QVERIFY(!span->keyed);
    }

    void aSettleWithoutAnimationHasNoSpan()
    {
        Rig rig;
        rig.model.zoomTo(ZoomTarget::Overview, rig.at(0ms));
        QVERIFY(!rig.model.settleSpan().has_value());
    }
};

QTEST_APPLESS_MAIN(TestLayoutZoomModel)
#include "test_layout_zoom_model.moc"
