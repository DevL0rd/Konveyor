#include "zoomrig.h"

#include <QRandomGenerator>
#include <QTest>

#include <stdexcept>

namespace
{

KdeState randomKdeState(QRandomGenerator &random)
{
    return kdeState(1.0 + random.bounded(3) * 0.25, random.bounded(2) == 0);
}

void applyRandomAction(Rig &rig, QRandomGenerator &random, Duration now)
{
    switch (random.bounded(8)) {
    case 0:
        rig.model.beginDirect(ZoomDevice::TouchpadPinch, rig.focus, randomKdeState(random), now);
        break;
    case 1:
        rig.model.pinchTo(0.05 + random.generateDouble() * 2.5, rig.focus, now);
        break;
    case 2:
        rig.model.scrollBy(random.bounded(400) - 200.0, now);
        break;
    case 3:
        rig.model.endDirect(now);
        break;
    case 4:
        rig.model.wheel((random.bounded(5) - 2) * 60.0, rig.focus, randomKdeState(random), now);
        break;
    case 5:
        rig.model.zoomTo(random.bounded(2) == 0 ? ZoomTarget::Overview : ZoomTarget::Workspace, now);
        break;
    case 6:
        rig.model.kdeActivityChanged(random.bounded(2) == 0, now);
        break;
    default:
        rig.model.setReturn({Output, random.bounded(3)});
        break;
    }
}

bool stateIsFinite(const Rig &rig)
{
    const ZoomState state = rig.model.state();
    const std::optional<ZoomFrame> frame = rig.model.frame(Output);
    return std::isfinite(state.u) && std::isfinite(state.z) && std::isfinite(state.t) && frame.has_value()
        && std::isfinite(frame->camera.x()) && std::isfinite(frame->camera.y());
}

QString runRandomSequence(quint32 seed)
{
    ZoomSettings settings;
    settings.animate = seed % 2 == 0;
    Rig rig(settings);
    QRandomGenerator random(seed);
    std::chrono::milliseconds time = 0ms;
    for (int step = 0; step < 400; ++step) {
        time += std::chrono::milliseconds(random.bounded(1, 40));
        const Duration now = rig.at(time);
        applyRandomAction(rig, random, now);
        rig.model.evaluate(now, rig.stacks);
        if (!stateIsFinite(rig)) {
            return QStringLiteral("seed %1 step %2 left the zoom state or camera non-finite or without a frame").arg(seed).arg(step);
        }
        rig.model.takeMagnifierTargets();
        rig.model.takeReturnToActivate();
    }
    rig.model.endDirect(rig.at(time + 1ms));
    rig.model.zoomTo(ZoomTarget::Workspace, rig.at(time + 2ms));
    rig.evaluate(time + 60000ms);
    const ZoomState state = rig.model.state();
    if (state.phase != ZoomPhase::Rest || state.u != 0.0) {
        return QStringLiteral("seed %1 did not settle back to the workspace: u is %2").arg(seed).arg(state.u);
    }
    return {};
}

}

class TestLayoutZoomModel : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void settingsComeFromTheConfig()
    {
        Konveyor::Config::Config config;
        config.overview.zoom = 0.4;
        config.overview.cardGap = 30;
        config.overview.cardRadius = 9;
        config.overview.backdropDim = 0.25;
        config.zoom.magnifier = false;
        config.zoom.touchpadSpeed = 0.01;
        config.animations.enabled = true;
        config.animations.reduceMotion = false;
        const ZoomSettings settings = zoomSettingsFrom(config);
        QVERIFY(!settings.magnifier);
        QCOMPARE(settings.touchpadSpeed, 0.01);
        QCOMPARE(settings.overviewZoom, 0.4);
        QCOMPARE(settings.look, (OverviewLook {30, 9, 0.25}));
        QVERIFY(settings.animate);
        config.animations.reduceMotion = true;
        QVERIFY(!zoomSettingsFrom(config).animate);
        QVERIFY(near(settings.overviewLog(), std::log(0.4)));
    }

    void aKdeStateWithoutAStepIsRejected()
    {
        Rig rig;
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, rig.model.wheel(120, rig.focus, KdeState {1.0, false, 1.0, 180ms}, rig.at(0ms)));
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, rig.model.wheel(120, rig.focus, KdeState {1.0, false, 1.2, 0ms}, rig.at(0ms)));
    }

    void aFreshModelRestsAtTheWorkspaceAlignedToTheActiveCard()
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
        QCOMPARE(frame->camera, alignedCamera(rig.stacks.first()));
        QVERIFY(!rig.model.frame(QStringLiteral("other")).has_value());
    }

    void zoomingToTheOverviewRestsAtTheOverviewZoom()
    {
        Rig rig;
        rig.model.zoomTo(ZoomTarget::Overview, rig.at(0ms));
        rig.evaluate(16ms);
        const ZoomState state = rig.model.state();
        QVERIFY(near(state.u, std::log(0.5)));
        QVERIFY(near(state.z, 0.5));
        QVERIFY(near(state.t, 1.0));
        QCOMPARE(state.phase, ZoomPhase::Rest);
        QVERIFY(rig.model.isActive());
        QCOMPARE(rig.model.frame(Output)->camera, restCamera(rig.stacks.first(), rig.model.settings().look));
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
        QCOMPARE(rig.model.frame(Output)->camera, alignedCamera(rig.stacks.first()));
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
        QVERIFY(midway > std::log(0.5) - 0.2);
        QVERIFY(rig.model.isActive());
        rig.evaluate(5000ms);
        QCOMPARE(rig.model.state().phase, ZoomPhase::Rest);
        QVERIFY(near(rig.model.state().u, std::log(0.5)));
    }

    void pinchingFollowsTheFingersAndRubberBandsPastTheEnds()
    {
        Rig rig;
        rig.model.beginDirect(ZoomDevice::TouchpadPinch, rig.focus, kdeState(), rig.at(0ms));
        rig.model.pinchTo(0.5, rig.focus, rig.at(10ms));
        QVERIFY(near(rig.model.state().u, std::log(0.5)));
        QCOMPARE(rig.model.state().phase, ZoomPhase::Direct);
        rig.model.pinchTo(0.05, rig.focus, rig.at(20ms));
        QVERIFY(rig.model.state().u < std::log(0.5));
        rig.model.pinchTo(2.0, rig.focus, rig.at(30ms));
        QVERIFY(rig.model.state().u > 0.0);
        QVERIFY(rig.model.state().u < std::log(2.0));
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
        toOverview.model.pinchTo(0.55, toOverview.focus, toOverview.at(10ms));
        toOverview.model.endDirect(toOverview.at(20ms));
        QCOMPARE(toOverview.model.state().target, ZoomTarget::Overview);
        QVERIFY(near(toOverview.model.state().u, std::log(0.5)));

        Rig toWorkspace;
        toWorkspace.model.beginDirect(ZoomDevice::TouchpadPinch, toWorkspace.focus, kdeState(), toWorkspace.at(0ms));
        toWorkspace.model.pinchTo(0.95, toWorkspace.focus, toWorkspace.at(10ms));
        toWorkspace.model.endDirect(toWorkspace.at(20ms));
        QCOMPARE(toWorkspace.model.state().target, ZoomTarget::Workspace);
        QCOMPARE(toWorkspace.model.state().u, 0.0);
    }

    void scrollingMovesTheZoomByTheTouchpadSpeed()
    {
        Rig rig;
        rig.model.beginDirect(ZoomDevice::TouchpadScroll, rig.focus, kdeState(), rig.at(0ms));
        rig.model.scrollBy(100, rig.at(10ms));
        QVERIFY(near(rig.model.state().u, -100 * rig.model.settings().touchpadSpeed, 1e-9));
    }

    void pinchingBackOutOfTheOverviewChoosesTheReturnWorkspaceOnce()
    {
        Rig rig;
        rig.model.beginDirect(ZoomDevice::TouchpadPinch, rig.focus, kdeState(), rig.at(0ms));
        rig.model.pinchTo(0.5, rig.focus, rig.at(10ms));
        rig.evaluate(10ms);
        QVERIFY(!rig.model.takeReturnToActivate().has_value());
        rig.model.pinchTo(0.8, rig.focus, rig.at(20ms));
        rig.evaluate(20ms);
        const std::optional<ReturnWorkspace> chosen = rig.model.takeReturnToActivate();
        QVERIFY(chosen.has_value());
        QCOMPARE(chosen->output, Output);
        QVERIFY(chosen->row >= 0 && chosen->row < 3);
        QVERIFY(!rig.model.takeReturnToActivate().has_value());
    }

    void anExplicitReturnWinsWhenSettlingBackToTheWorkspace()
    {
        ZoomSettings settings;
        settings.animate = true;
        Rig rig(settings);
        rig.model.zoomTo(ZoomTarget::Overview, rig.at(0ms));
        rig.evaluate(5000ms);
        rig.model.setReturn({Output, 0});
        rig.model.zoomTo(ZoomTarget::Workspace, rig.at(5000ms));
        rig.evaluate(5016ms);
        const std::optional<ReturnWorkspace> chosen = rig.model.takeReturnToActivate();
        QVERIFY(chosen.has_value());
        QCOMPARE(chosen->row, 0);
        rig.evaluate(10000ms);
        QVERIFY(!rig.model.isActive());
    }

    void anOutputWithoutFocusReturnsToItsActiveWorkspace()
    {
        ZoomSettings settings;
        settings.animate = true;
        Rig rig(settings);
        rig.focus.output = QStringLiteral("DP-2");
        rig.model.zoomTo(ZoomTarget::Overview, rig.at(0ms));
        rig.evaluate(5000ms);
        rig.model.zoomTo(ZoomTarget::Workspace, rig.at(5000ms));
        rig.evaluate(5016ms);
        QVERIFY(!rig.model.takeReturnToActivate().has_value());
        rig.evaluate(10000ms);
        QCOMPARE(rig.model.frame(Output)->camera, alignedCamera(rig.stacks.first()));
    }

    void wheelNotchesAccumulateAndOpposingNotchesResetTheRemainder()
    {
        Rig rig;
        rig.model.wheel(60, rig.focus, kdeState(), rig.at(0ms));
        QVERIFY(rig.model.takeMagnifierTargets().empty());
        rig.model.wheel(60, rig.focus, kdeState(), rig.at(1ms));
        const std::vector<double> targets = rig.model.takeMagnifierTargets();
        QCOMPARE(targets.size(), std::size_t(1));
        QVERIFY(near(targets.front(), 1.2));
        QVERIFY(rig.model.takeMagnifierTargets().empty());
        rig.model.wheel(60, rig.focus, kdeState(1.2, true), rig.at(2ms));
        rig.model.wheel(-60, rig.focus, kdeState(1.2, true), rig.at(3ms));
        QVERIFY(rig.model.takeMagnifierTargets().empty());
    }

    void aDownwardNotchWithoutMagnificationOpensTheOverviewAndAnUpwardOneClosesIt()
    {
        Rig rig;
        rig.model.wheel(-120, rig.focus, kdeState(), rig.at(0ms));
        QVERIFY(near(rig.model.state().u, std::log(0.5)));
        rig.model.wheel(120, rig.focus, kdeState(), rig.at(1ms));
        QCOMPARE(rig.model.state().u, 0.0);
    }

    void aDownwardNotchFirstUndoesTheMagnification()
    {
        Rig rig;
        rig.model.wheel(-120, rig.focus, kdeState(1.2, true), rig.at(0ms));
        const std::vector<double> targets = rig.model.takeMagnifierTargets();
        QCOMPARE(targets.size(), std::size_t(1));
        QVERIFY(near(targets.front(), 1.0));
        QCOMPARE(rig.model.state().u, 0.0);
    }

    void aDownwardNotchWhileTheMagnifierIsStillSettlingWaitsForItToRest()
    {
        Rig rig;
        rig.model.wheel(-120, rig.focus, kdeState(1.0, true), rig.at(0ms));
        QVERIFY(rig.model.awaitingKdeRest());
        QCOMPARE(rig.model.state().u, 0.0);
        rig.model.kdeActivityChanged(false, rig.at(10ms));
        QVERIFY(!rig.model.awaitingKdeRest());
        QVERIFY(near(rig.model.state().u, std::log(0.5)));
    }

    void disablingTheMagnifierSkipsItsSteps()
    {
        ZoomSettings settings = instant();
        settings.magnifier = false;
        Rig rig(settings);
        rig.model.wheel(120, rig.focus, kdeState(), rig.at(0ms));
        QVERIFY(rig.model.takeMagnifierTargets().empty());
    }

    void resetDropsEverythingAndRestsAtTheWorkspace()
    {
        Rig rig;
        rig.model.zoomTo(ZoomTarget::Overview, rig.at(0ms));
        rig.evaluate(16ms);
        rig.model.setReturn({Output, 1});
        rig.model.reset();
        QCOMPARE(rig.model.state().u, 0.0);
        QVERIFY(!rig.model.isActive());
        QVERIFY(!rig.model.takeReturnToActivate().has_value());
        rig.evaluate(32ms);
        QCOMPARE(rig.model.frame(Output)->camera, alignedCamera(rig.stacks.first()));
    }

    void randomGestureSequencesStayFiniteAndAlwaysSettleBackToTheWorkspace()
    {
        QStringList failures;
        for (quint32 seed = 1; seed <= 40; ++seed) {
            failures.append(runRandomSequence(seed));
        }
        failures.removeAll(QString());
        QVERIFY2(failures.isEmpty(), qPrintable(failures.join(QLatin1Char('\n'))));
    }

    void releasingAnInwardPinchKeepsTheReturnWorkspaceItChose()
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
            if (const std::optional<ReturnWorkspace> chosen = rig.model.takeReturnToActivate()) {
                rows.append(chosen->row);
            }
        }
        rig.model.endDirect(rig.at(320ms));
        rig.evaluate(5000ms);
        QVERIFY(!rig.model.takeReturnToActivate().has_value());
        QCOMPARE(rows, QList<int>({1}));
    }

    void changingTheOverviewZoomWhileRestingInItMovesTheRestZoom()
    {
        Rig rig;
        rig.model.zoomTo(ZoomTarget::Overview, rig.at(0ms));
        ZoomSettings changed = instant();
        changed.overviewZoom = 0.3;
        rig.model.setSettings(changed, rig.at(10ms));
        QVERIFY(near(rig.model.state().u, std::log(0.3)));
    }
};

QTEST_APPLESS_MAIN(TestLayoutZoomModel)
#include "test_layout_zoom_model.moc"
