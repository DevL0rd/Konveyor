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
    switch (random.bounded(11)) {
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
        rig.model.wheel((random.bounded(5) - 2) * 60.0, rig.focus, randomKdeState(random), now, now);
        break;
    case 5:
        rig.model.zoomTo(random.bounded(2) == 0 ? ZoomTarget::Overview : ZoomTarget::Workspace, now);
        break;
    case 6:
        rig.model.kdeActivityChanged(random.bounded(2) == 0, now);
        break;
    case 7:
        rig.model.setReturn({Output, random.bounded(3)});
        break;
    case 8:
        rig.model.pan(Output, QPointF(random.bounded(400) - 200.0, random.bounded(400) - 200.0), now);
        break;
    case 9:
        rig.model.releasePan(now);
        break;
    default:
        rig.model.follow(Output, QPointF(random.bounded(4000), random.bounded(4000)));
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
    Rig rig(settings, {makeWide()});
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
        rig.model.takeLanding();
    }
    rig.model.releasePan(rig.at(time + 1ms));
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

class TestLayoutZoomCamera : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void theLimitsComeFromTheStacks()
    {
        Rig rig;
        const ZoomLimits expected = zoomLimits(rig.stacks, Output);
        QVERIFY(rig.model.limits().has_value());
        QCOMPARE(rig.model.limits()->overview, expected.overview);
        QCOMPARE(rig.model.limits()->floor, expected.floor);
    }

    void zoomingBeforeTheFirstEvaluateWaitsForTheLimits()
    {
        ManualClock clock {Duration::zero()};
        ZoomModel model(clock, instant());
        model.setFocus({Output, QPointF(960, 540)});
        model.zoomTo(ZoomTarget::Overview, Duration::zero());
        QCOMPARE(model.state().u, 0.0);
        const QList<WorkspaceStack> stacks {makeStack()};
        model.evaluate(Duration::zero(), stacks);
        QVERIFY(near(model.state().u, std::log(zoomLimits(stacks, Output).overview)));
    }

    void zoomingWithoutAFocusedOutputFailsLoudly()
    {
        ManualClock clock {Duration::zero()};
        ZoomModel model(clock, instant());
        model.zoomTo(ZoomTarget::Overview, Duration::zero());
        const QList<WorkspaceStack> stacks {makeStack()};
        QVERIFY_THROWS_EXCEPTION(std::logic_error, model.evaluate(Duration::zero(), stacks));
    }

    void evaluatingForAnOutputWithoutAStackFailsLoudly()
    {
        Rig rig;
        rig.focus.output = QStringLiteral("HDMI-1");
        rig.model.setFocus(rig.focus);
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, rig.evaluate(1ms));
    }

    void panningMovesTheCameraByTheDeltaOverTheZoomAndMomentumStaysInBounds()
    {
        Rig rig(instant(), {makeWide()});
        rig.model.zoomTo(ZoomTarget::Overview, rig.at(0ms));
        rig.evaluate(16ms);
        const QPointF before = rig.model.frame(Output)->camera;
        const double zoom = rig.model.limits()->overview;
        rig.model.pan(Output, QPointF(100, 0), rig.at(20ms));
        rig.evaluate(24ms);
        QVERIFY(near(rig.model.frame(Output)->camera, before - QPointF(100, 0) / zoom, 1e-6));
        QVERIFY(rig.model.isActive());
        rig.model.pan(Output, QPointF(40, 0), rig.at(28ms));
        rig.model.releasePan(rig.at(30ms));
        rig.evaluate(32ms);
        const QPointF camera = rig.model.frame(Output)->camera;
        const CanvasView view = canvasView(rig.stacks.first(), camera, zoom);
        QVERIFY(near(boundCamera(rig.stacks.first(), view, 0), camera, 1e-6));
    }

    void panningAnimatedMomentumSettlesInsideTheBounds()
    {
        ZoomSettings settings;
        settings.animate = true;
        Rig rig(settings);
        rig.model.zoomTo(ZoomTarget::Overview, rig.at(0ms));
        rig.evaluate(5000ms);
        const double zoom = rig.model.limits()->overview;
        for (int index = 0; index < 10; ++index) {
            rig.model.pan(Output, QPointF(-600, 0), rig.at(std::chrono::milliseconds(5000 + 8 * index)));
            rig.evaluate(std::chrono::milliseconds(5000 + 8 * index));
        }
        rig.model.releasePan(rig.at(5080ms));
        rig.evaluate(5090ms);
        QVERIFY(rig.model.isActive());
        rig.evaluate(12000ms);
        const QPointF camera = rig.model.frame(Output)->camera;
        QVERIFY(near(boundCamera(rig.stacks.first(), canvasView(rig.stacks.first(), camera, zoom), 0), camera, 1e-6));
        rig.evaluate(12016ms);
        QVERIFY(near(rig.model.frame(Output)->camera, camera));
    }

    void panningOutsideTheOverviewDoesNothing()
    {
        Rig rig;
        rig.model.pan(Output, QPointF(100, 100), rig.at(0ms));
        rig.evaluate(16ms);
        QCOMPARE(rig.model.frame(Output)->camera, alignedCamera(rig.stacks.first(), 1));
    }

    void followingMovesTheCameraToTheTarget()
    {
        ZoomSettings settings;
        settings.animate = true;
        Rig rig(settings);
        rig.model.zoomTo(ZoomTarget::Overview, rig.at(0ms));
        rig.evaluate(5000ms);
        const WorkspaceStack &stack = rig.stacks.first();
        const double zoom = rig.model.limits()->overview;
        const QPointF target = boundCamera(stack, canvasView(stack, QPointF(1500, 1200), zoom), 0);
        rig.model.follow(Output, QPointF(1500, 1200));
        rig.evaluate(5016ms);
        QVERIFY(rig.model.isActive());
        rig.evaluate(10000ms);
        QVERIFY(near(rig.model.frame(Output)->camera, target, 1e-3));
    }

    void followingFarPastTheContentStopsAtItsEdge()
    {
        ZoomSettings settings;
        settings.animate = true;
        Rig rig(settings, {makeWide()});
        rig.model.zoomTo(ZoomTarget::Overview, rig.at(0ms));
        rig.evaluate(5000ms);
        const WorkspaceStack &stack = rig.stacks.first();
        const double zoom = rig.model.limits()->overview;
        for (int notch = 0; notch < 40; ++notch) {
            rig.model.follow(Output, rig.model.cameraGoal(Output) + QPointF(0, 4000));
            rig.evaluate(std::chrono::milliseconds(5016 + 16 * notch));
        }
        for (int notch = 0; notch < 40; ++notch) {
            rig.model.follow(Output, rig.model.cameraGoal(Output) + QPointF(4000, 0));
            rig.evaluate(std::chrono::milliseconds(6000 + 16 * notch));
        }
        for (int ms = 7000; ms <= 12000; ms += 16) {
            rig.evaluate(std::chrono::milliseconds(ms));
            const CanvasView view = canvasView(stack, rig.model.frame(Output)->camera, zoom);
            QVERIFY(stack.workArea.intersects(toScreen(stack, view, contentBounds(stack))));
        }
        const CanvasView view = canvasView(stack, rig.model.frame(Output)->camera, zoom);
        QVERIFY(near(boundCamera(stack, view, 0), view.camera, 1e-3));
        QVERIFY(std::abs(toScreen(stack, view, contentBounds(stack)).right() - stack.workArea.right()) < 1e-2);
    }

    void aGrowingContentFloorSpringsTheZoomToTheNewFloor()
    {
        Rig rig(instant(), {makeStack()});
        rig.model.zoomTo(ZoomTarget::Overview, rig.at(0ms));
        rig.evaluate(16ms);
        QVERIFY(near(rig.model.state().u, rig.overviewLog()));
        rig.stacks = {makeWide()};
        rig.evaluate(32ms);
        for (int notch = 0; notch < 20; ++notch) {
            const Duration time = rig.at(std::chrono::milliseconds(40 + notch));
            rig.model.wheel(-120, rig.focus, kdeState(), time, time);
        }
        const double deep = rig.model.state().u;
        QVERIFY(near(deep, rig.floorLog()));
        QVERIFY(deep < rig.overviewLog());
        rig.stacks = {makeStack()};
        rig.evaluate(48ms);
        QVERIFY(near(rig.model.state().u, rig.floorLog()));
        QVERIFY(rig.model.state().u > deep - 1e-9);
    }

    void zoomingOutToTheFloorAroundAnyPointFramesEveryWindow()
    {
        Rig rig(instant(), {makeWide()});
        rig.model.zoomTo(ZoomTarget::Overview, rig.at(0ms));
        rig.evaluate(16ms);
        const ZoomFocus corner {Output, QPointF(1800, 1000)};
        for (int notch = 0; notch < 40; ++notch) {
            const std::chrono::milliseconds time(32 + notch * 8);
            rig.model.wheel(-120, corner, kdeState(), rig.at(time), rig.at(time));
            rig.evaluate(time + 1ms);
        }
        QVERIFY(near(rig.model.state().u, rig.floorLog(), 1e-3));
        const WorkspaceStack &stack = rig.stacks.first();
        const ZoomFrame frame = *rig.model.frame(Output);
        const CanvasView view = canvasView(stack, frame.camera, frame.z);
        QVERIFY(stack.workArea.adjusted(-1, -1, 1, 1).contains(toScreen(stack, view, contentBounds(stack))));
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
        QVERIFY(!rig.model.takeLanding().has_value());
        rig.evaluate(32ms);
        QCOMPARE(rig.model.frame(Output)->camera, alignedCamera(rig.stacks.first(), 1));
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

    void aDraggedWindowHoldsTheCameraWhileTheRowsChangeUnderIt()
    {
        Rig rig(instant(), {makeWide()});
        rig.model.zoomTo(ZoomTarget::Overview, rig.at(0ms));
        rig.evaluate(16ms);
        const QPointF before = rig.model.frame(Output)->camera;
        QList<StackWindow> &row = rig.stacks.first().workspaces[1].windows;
        const StackWindow lifted = row.takeLast();
        rig.stacks.first().dragged = StackDrag {1, lifted};
        rig.evaluate(32ms);
        QVERIFY(near(rig.model.frame(Output)->camera, before));
        rig.stacks.first().dragged.reset();
        rig.evaluate(48ms);
        QVERIFY(!near(rig.model.frame(Output)->camera, before));
    }
};

QTEST_APPLESS_MAIN(TestLayoutZoomCamera)
#include "test_layout_zoom_camera.moc"
