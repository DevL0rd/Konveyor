#pragma once

#include "anim/animation.h"
#include "layout/common/velocitytracker.h"
#include "layout/overview/canvas.h"
#include "layout/overview/zoomtypes.h"

#include <QHash>
#include <QList>

#include <functional>
#include <optional>
#include <vector>

namespace Konveyor::Layout
{

struct SettleSpan
{
    double from = 0;
    double to = 0;
    bool keyed = false;
};

struct ZoomState
{
    double u = 0;
    double z = 1;
    double t = 0;
    ZoomPhase phase = ZoomPhase::Rest;
    ZoomTarget target = ZoomTarget::Workspace;
    double kdeTarget = 1;
};

class ZoomModel
{
public:
    ZoomModel(const Anim::Clock &clock, const ZoomSettings &settings);

    void setSettings(const ZoomSettings &settings, Anim::Duration now);
    const ZoomSettings &settings() const { return m_settings; }

    void setFocus(const ZoomFocus &focus);
    void setFocusedWindows(const QHash<QString, WindowId> &focused);

    void beginDirect(ZoomDevice device, const ZoomFocus &focus, const KdeState &kde, Anim::Duration now);
    void pinchTo(double scale, const ZoomFocus &focus, Anim::Duration now);
    void scrollBy(double dy, Anim::Duration now);
    void endDirect(Anim::Duration now);

    void wheel(double units, const ZoomFocus &focus, const KdeState &kde, Anim::Duration now, Anim::Duration inputTime);
    void zoomTo(ZoomTarget target, Anim::Duration now);
    void kdeActivityChanged(bool active, Anim::Duration now);
    void setReturn(const ReturnWorkspace &target);
    void reset();

    void pan(const QString &output, QPointF screenDelta, Anim::Duration now);
    void releasePan(Anim::Duration now);
    void follow(const QString &output, QPointF canvasCamera);
    QPointF cameraGoal(const QString &output) const;

    void evaluate(Anim::Duration now, const QList<WorkspaceStack> &stacks);

    ZoomState state() const;
    std::optional<ZoomFrame> frame(const QString &output) const;
    std::optional<ZoomLimits> limits() const;
    std::optional<SettleSpan> settleSpan() const;
    std::vector<double> takeMagnifierTargets();
    std::optional<ReturnWorkspace> takeLanding();
    bool isActive() const;
    bool animating() const;
    bool awaitingKdeRest() const { return m_phase == ZoomPhase::AwaitingKdeRest; }

private:
    struct OutputCamera
    {
        QPointF position;
        QPointF release;
        QPointF releaseVelocity;
        QPointF dragFrom;
        bool valid = false;
        bool dragging = false;
        bool released = false;
        std::optional<QPointF> goal;
        VelocityTracker trackX;
        VelocityTracker trackY;
        std::optional<Anim::Animation> animX;
        std::optional<Anim::Animation> animY;
    };

    struct CameraStep
    {
        double t = 0;
        double z = 1;
        double tPrevious = 0;
        double zPrevious = 1;
    };

    enum class RestKind
    {
        Workspace,
        Overview
    };

    enum class GestureSide
    {
        Undecided,
        Overview,
        Magnifier
    };

    enum class SettleKind
    {
        Workspace,
        Overview,
        Floor,
        Value
    };

    double uOverview() const;
    double uFloor() const;
    double bandT(double u) const;
    double floorProgress(double u) const;
    double rubberAbove(double over) const;
    double rubberBelow(double under) const;
    double kdeStepLog() const;
    bool defer(std::function<void()> operation);
    void refreshLimits(const QList<WorkspaceStack> &stacks);
    void conformToLimits(Anim::Duration now);
    void applyDisplacement(double displacement, Anim::Duration now);
    void emitSteps(double displacement);
    void setShown(double u, Anim::Duration now);
    void startSettle(SettleKind kind, double value, double velocity, Anim::Duration now, bool keyed = false);
    double settleTarget(SettleKind kind, double value) const;
    void finishRest();
    void restHere();
    void notch(int direction, Anim::Duration now, Anim::Duration inputTime);
    void notchIn(double base, bool inOverview, double velocity, Anim::Duration now, Anim::Duration inputTime);
    void notchOut(double base, double velocity, Anim::Duration now, Anim::Duration inputTime);
    void armDetent(int direction, Anim::Duration inputTime);
    bool heldAtOne(int direction, Anim::Duration inputTime);
    void stopAtOne(Anim::Duration now);
    void showOverviewSide(double raw, Anim::Duration now);
    void adoptKde(const KdeState &kde);
    void stepSettle(Anim::Duration now);
    void choosePointerLanding(const QList<WorkspaceStack> &stacks);
    void resolveLanding(const QList<WorkspaceStack> &stacks);
    void updateCameras(const QList<WorkspaceStack> &stacks, Anim::Duration now);
    ZoomFrame stepStack(const WorkspaceStack &stack, const CameraStep &step, Anim::Duration now);
    std::optional<WindowId> focusedOn(const QString &output) const;
    QPointF initialCamera(const WorkspaceStack &stack) const;
    QPointF landingCamera(const WorkspaceStack &stack) const;
    QPointF shownCamera(const WorkspaceStack &stack, const OutputCamera &camera) const;
    std::optional<ReturnWorkspace> landingFor(const QString &output) const;
    void chooseLanding(const WorkspaceStack &stack, const QPointF &camera, double zoom);
    void directCamera(const WorkspaceStack &stack, OutputCamera &camera, const CameraStep &step);
    void settleCamera(const WorkspaceStack &stack, OutputCamera &camera);
    void fitTowardsFloor(const WorkspaceStack &stack, OutputCamera &camera) const;
    void restCameraStep(const WorkspaceStack &stack, OutputCamera &camera, Anim::Duration now);
    void startMomentum(const WorkspaceStack &stack, OutputCamera &camera);
    void keepInBounds(const WorkspaceStack &stack, OutputCamera &camera, Anim::Duration now);
    void moveCamera(OutputCamera &camera, const QPointF &target, const QPointF &velocity);

    Anim::Clock m_clock;
    ZoomSettings m_settings;
    ZoomPhase m_phase = ZoomPhase::Rest;
    ZoomTarget m_target = ZoomTarget::Workspace;
    RestKind m_rest = RestKind::Workspace;
    std::optional<ZoomLimits> m_limits;
    std::vector<std::function<void()>> m_deferred;
    QHash<QString, WindowId> m_focusedWindows;
    double m_u = 0;
    double m_previousU = 0;
    Anim::Duration m_lastTime {};
    ZoomFocus m_focus;
    double m_kdeStep = 0;
    Anim::Duration m_kdeStepTime {};
    double m_kdeLog = 0;
    double m_kdeLogStart = 0;
    bool m_kdeBusy = false;
    std::vector<double> m_kdeOut;
    double m_wheelAccumulator = 0;
    ZoomDevice m_device = ZoomDevice::Wheel;
    double m_start = 0;
    double m_displacement = 0;
    double m_base = 0;
    double m_carry = 0;
    VelocityTracker m_tracker;
    std::optional<Anim::Animation> m_spring;
    SettleKind m_settleKind = SettleKind::Workspace;
    double m_settleValue = 0;
    double m_settleFrom = 0;
    double m_settleTo = 0;
    bool m_settleKeyed = false;
    bool m_settleFresh = false;
    bool m_settledNow = false;
    GestureSide m_side = GestureSide::Undecided;
    std::optional<Anim::Duration> m_detentTime;
    int m_detentDirection = 0;
    bool m_releasedOutward = false;
    std::optional<ReturnWorkspace> m_explicitLanding;
    std::optional<ReturnWorkspace> m_chosenLanding;
    std::optional<ReturnWorkspace> m_pendingLanding;
    bool m_pointerLanding = false;
    QHash<QString, OutputCamera> m_cameras;
    QHash<QString, ZoomFrame> m_frames;
};

}
