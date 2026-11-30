#include "layout/overview/zoommodel.h"

#include <algorithm>
#include <cmath>

namespace Konveyor::Layout
{

std::optional<WindowId> ZoomModel::focusedOn(const QString &output) const
{
    const auto found = m_focusedWindows.constFind(output);
    return found == m_focusedWindows.constEnd() ? std::nullopt : std::optional<WindowId>(*found);
}

QPointF ZoomModel::initialCamera(const WorkspaceStack &stack) const
{
    if (m_u < -ZoomEpsilon && m_rest == RestKind::Overview) {
        return restCamera(stack, std::exp(m_u), focusedOn(stack.output));
    }
    return alignedCamera(stack, stack.position);
}

std::optional<ReturnWorkspace> ZoomModel::landingFor(const QString &output) const
{
    for (const std::optional<ReturnWorkspace> &landing : {m_pendingLanding, m_explicitLanding, m_chosenLanding}) {
        if (landing && landing->output == output) {
            return landing;
        }
    }
    return std::nullopt;
}

QPointF ZoomModel::landingCamera(const WorkspaceStack &stack) const
{
    const std::optional<ReturnWorkspace> landing = landingFor(stack.output);
    return alignedCamera(stack, landing ? landing->row : stack.position);
}

QPointF ZoomModel::shownCamera(const WorkspaceStack &stack, const OutputCamera &camera) const
{
    if (!camera.dragging) {
        return camera.position;
    }
    return boundCameraFrom(stack, canvasView(stack, camera.position, std::exp(m_u)), m_settings.rubberStrength, camera.dragFrom);
}

void ZoomModel::chooseLanding(const WorkspaceStack &stack, const QPointF &camera, double zoom)
{
    m_chosenLanding = ReturnWorkspace {stack.output, rowAt(stack, canvasView(stack, camera, zoom), m_focus.point)};
}

double ZoomModel::floorProgress(double u) const
{
    const double span = uOverview() - uFloor();
    return span > ZoomEpsilon ? std::clamp((u - uFloor()) / span, 0.0, 1.0) : 1.0;
}

void ZoomModel::fitTowardsFloor(const WorkspaceStack &stack, OutputCamera &camera) const
{
    const double progress = floorProgress(m_u);
    const double previous = floorProgress(m_previousU);
    if (progress < previous - ZoomEpsilon) {
        const QPointF target = fitCamera(stack, std::exp(m_u));
        camera.position = target + (camera.position - target) * (progress / previous);
    }
}

void ZoomModel::directCamera(const WorkspaceStack &stack, OutputCamera &camera, const CameraStep &step)
{
    const bool zoomingIn = m_u > m_previousU + ZoomEpsilon;
    if (stack.output != m_focus.output) {
        if (step.t > step.tPrevious + ZoomEpsilon && step.tPrevious < 1.0 - ZoomEpsilon) {
            const QPointF rest = restCamera(stack, std::exp(uOverview()), focusedOn(stack.output));
            camera.position = rest + (camera.position - rest) * ((1.0 - step.t) / (1.0 - step.tPrevious));
        } else if (zoomingIn && step.tPrevious > ZoomEpsilon) {
            const QPointF target = alignedCamera(stack, stack.position);
            camera.position = target + (camera.position - target) * (step.t / step.tPrevious);
        }
        fitTowardsFloor(stack, camera);
        return;
    }
    const QPointF local = m_focus.point - stack.geometry.topLeft() - canvasView(stack, {}, 1).centre;
    camera.position += local / step.zPrevious - local / step.z;
    fitTowardsFloor(stack, camera);
    if (!zoomingIn || step.t >= 1.0 - ZoomEpsilon) {
        return;
    }
    if (step.tPrevious <= ZoomEpsilon) {
        camera.position = alignedCamera(stack, stack.position);
        return;
    }
    if (!m_chosenLanding) {
        chooseLanding(stack, camera.position, step.z);
    }
    const QPointF target = alignedCamera(stack, m_chosenLanding->row);
    camera.position = target + (camera.position - target) * (step.t / step.tPrevious);
}

void ZoomModel::settleCamera(const WorkspaceStack &stack, OutputCamera &camera)
{
    const bool toWorkspace = m_settleKind == SettleKind::Workspace;
    const bool toOverview = m_settleKind == SettleKind::Overview && m_settleFrom > uOverview() + ZoomEpsilon;
    if (m_settleFresh) {
        camera.release = camera.position;
    }
    if (!toWorkspace && !toOverview) {
        if (stack.output == m_focus.output) {
            const QPointF local = m_focus.point - stack.geometry.topLeft() - canvasView(stack, {}, 1).centre;
            camera.position += local / std::exp(m_previousU) - local / std::exp(m_u);
        }
        fitTowardsFloor(stack, camera);
        return;
    }
    const double span = m_settleTo - m_settleFrom;
    const double progress = std::abs(span) < ZoomEpsilon ? 1.0 : std::clamp((m_u - m_settleFrom) / span, 0.0, 1.0);
    const QPointF target = toWorkspace ? landingCamera(stack) : restCamera(stack, std::exp(uOverview()), focusedOn(stack.output));
    camera.position = camera.release + (target - camera.release) * progress;
}

ZoomFrame ZoomModel::stepStack(const WorkspaceStack &stack, const CameraStep &step, Anim::Duration now)
{
    OutputCamera &camera = m_cameras[stack.output];
    if (m_phase == ZoomPhase::Rest && m_rest == RestKind::Workspace) {
        camera = OutputCamera {};
        return {m_u, step.z, step.t, landingCamera(stack)};
    }
    if (!camera.valid) {
        camera.position = initialCamera(stack);
        camera.valid = true;
    }
    switch (m_phase) {
    case ZoomPhase::Rest:
        if (m_settledNow && m_settleKind == SettleKind::Overview && m_settleFrom > uOverview() + ZoomEpsilon) {
            camera.position = restCamera(stack, std::exp(uOverview()), focusedOn(stack.output));
        }
        restCameraStep(stack, camera, now);
        break;
    case ZoomPhase::AwaitingKdeRest:
        camera.position = alignedCamera(stack, stack.position);
        break;
    case ZoomPhase::Direct:
        directCamera(stack, camera, step);
        break;
    case ZoomPhase::Settling:
        settleCamera(stack, camera);
        break;
    }
    return {m_u, step.z, step.t, shownCamera(stack, camera)};
}

void ZoomModel::updateCameras(const QList<WorkspaceStack> &stacks, Anim::Duration now)
{
    const CameraStep step {bandT(m_u), std::exp(m_u), bandT(m_previousU), std::exp(m_previousU)};
    m_frames.clear();
    for (const WorkspaceStack &stack : stacks) {
        m_frames.insert(stack.output, stepStack(stack, step, now));
    }
    m_settleFresh = false;
    m_settledNow = false;
}

}
