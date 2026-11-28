#pragma once

#include "anim/animation.h"
#include "layout/common/velocitytracker.h"
#include "layout/overview/stackgeometry.h"
#include "layout/overview/zoomtypes.h"

#include <QHash>
#include <QList>

#include <optional>
#include <vector>

namespace Konveyor::Layout
{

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

    void beginDirect(ZoomDevice device, const ZoomFocus &focus, const KdeState &kde, Anim::Duration now);
    void pinchTo(double scale, const ZoomFocus &focus, Anim::Duration now);
    void scrollBy(double dy, Anim::Duration now);
    void endDirect(Anim::Duration now);

    void wheel(double units, const ZoomFocus &focus, const KdeState &kde, Anim::Duration now);
    void zoomTo(ZoomTarget target, Anim::Duration now);
    void kdeActivityChanged(bool active, Anim::Duration now);
    void setReturn(const ReturnWorkspace &target);
    void reset();

    void evaluate(Anim::Duration now, const QList<WorkspaceStack> &stacks);

    ZoomState state() const;
    std::optional<ZoomFrame> frame(const QString &output) const;
    std::vector<double> takeMagnifierTargets();
    std::optional<ReturnWorkspace> takeReturnToActivate();
    bool isActive() const;
    bool awaitingKdeRest() const { return m_phase == ZoomPhase::AwaitingKdeRest; }

private:
    struct OutputCamera
    {
        QPointF position;
        QPointF release;
        double previousT = 0;
        bool valid = false;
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

    double uOverview() const { return m_settings.overviewLog(); }
    double bandT(double u) const;
    double rubberAbove(double over) const;
    double rubberBelow(double under) const;
    void applyDisplacement(double displacement, Anim::Duration now);
    void emitSteps(double displacement);
    void setShown(double u, Anim::Duration now);
    void startSettle(ZoomTarget target, double velocity, Anim::Duration now);
    void finishRest(ZoomTarget target);
    void notch(int direction, Anim::Duration now);
    void adoptKde(const KdeState &kde);
    void stepSettle(Anim::Duration now);
    void updateCameras(const QList<WorkspaceStack> &stacks);
    QPointF derivedCamera(const WorkspaceStack &stack) const;
    int returnRowFor(const WorkspaceStack &stack, const OutputCamera &camera) const;
    void recordReturn(const QString &output, int row);
    void directCamera(const WorkspaceStack &stack, OutputCamera &camera, const CameraStep &step);
    int settleRow(const WorkspaceStack &stack, const OutputCamera &camera);
    void settleCamera(const WorkspaceStack &stack, OutputCamera &camera);
    ZoomFrame stepStack(const WorkspaceStack &stack, const CameraStep &step);

    Anim::Clock m_clock;
    ZoomSettings m_settings;
    ZoomPhase m_phase = ZoomPhase::Rest;
    ZoomTarget m_target = ZoomTarget::Workspace;
    RestKind m_rest = RestKind::Workspace;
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
    double m_settleFrom = 0;
    double m_settleTo = 0;
    bool m_settleFresh = false;
    double m_awaitVelocity = 0;
    bool m_releasedOutward = false;
    std::optional<ReturnWorkspace> m_explicitReturn;
    std::optional<ReturnWorkspace> m_return;
    bool m_returnChosen = false;
    bool m_returnReported = true;
    QHash<QString, OutputCamera> m_cameras;
    QHash<QString, ZoomFrame> m_frames;
};

}
