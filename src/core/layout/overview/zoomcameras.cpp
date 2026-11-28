#include "layout/overview/zoommodel.h"

#include <algorithm>
#include <cmath>

namespace Konveyor::Layout
{

QPointF ZoomModel::derivedCamera(const WorkspaceStack &stack) const
{
    return m_rest == RestKind::Overview && m_u < -ZoomEpsilon ? restCamera(stack, m_settings.look) : alignedCamera(stack);
}

int ZoomModel::returnRowFor(const WorkspaceStack &stack, const OutputCamera &camera) const
{
    const int rows = static_cast<int>(stack.workspaces.size());
    if (m_explicitReturn && m_explicitReturn->output == stack.output) {
        return std::clamp(m_explicitReturn->row, 0, rows - 1);
    }
    if (m_focus.output != stack.output) {
        return std::max(0, stack.activeIndex - 1);
    }
    const StackMetrics metrics = stackMetrics(stack, bandT(m_u), m_settings.look);
    const double z = std::exp(m_u);
    const QPointF local = m_focus.point - stack.geometry.topLeft();
    const QPointF anchored = camera.position + (local - metrics.centre) / z;
    const double row = std::round((anchored.y() - metrics.centre.y()) / std::max(metrics.stride, 1.0));
    return std::clamp(static_cast<int>(row), 0, rows - 1);
}

void ZoomModel::recordReturn(const QString &output, int row)
{
    m_returnChosen = true;
    m_return = ReturnWorkspace {output, row};
    m_returnReported = false;
}

void ZoomModel::directCamera(const WorkspaceStack &stack, OutputCamera &camera, const CameraStep &step)
{
    if (stack.output != m_focus.output) {
        const QPointF aligned = alignedCamera(stack);
        camera.position = aligned + (restCamera(stack, m_settings.look) - aligned) * step.t;
        return;
    }
    const StackMetrics metrics = stackMetrics(stack, step.t, m_settings.look);
    const QPointF local = m_focus.point - stack.geometry.topLeft();
    const QPointF anchored = camera.position + (local - metrics.centre) / step.zPrevious;
    camera.position = anchored - (local - metrics.centre) / step.z;
    if (m_u <= m_previousU + ZoomEpsilon) {
        return;
    }
    if (step.tPrevious <= ZoomEpsilon) {
        camera.position = alignedCamera(stack);
        return;
    }
    if (!m_returnChosen || !m_return) {
        recordReturn(stack.output, returnRowFor(stack, camera));
    }
    const QPointF target = alignedCameraAt(stack, m_return->row);
    camera.position = target + (camera.position - target) * (step.t / step.tPrevious);
}

int ZoomModel::settleRow(const WorkspaceStack &stack, const OutputCamera &camera)
{
    const int row = std::max(0, stack.activeIndex - 1);
    const bool explicitHere = m_explicitReturn && m_explicitReturn->output == stack.output;
    if (stack.output != m_focus.output && !explicitHere) {
        return row;
    }
    if (m_returnChosen && m_return) {
        return m_return->row;
    }
    const int chosen = returnRowFor(stack, camera);
    recordReturn(stack.output, chosen);
    return chosen;
}

void ZoomModel::settleCamera(const WorkspaceStack &stack, OutputCamera &camera)
{
    if (m_settleFresh) {
        camera.release = camera.position;
    }
    const double span = m_settleTo - m_settleFrom;
    const double progress = std::abs(span) < ZoomEpsilon ? 1.0 : std::clamp((m_u - m_settleFrom) / span, 0.0, 1.0);
    const QPointF target
        = m_target == ZoomTarget::Workspace ? alignedCameraAt(stack, settleRow(stack, camera)) : restCamera(stack, m_settings.look);
    camera.position = camera.release + (target - camera.release) * progress;
}

ZoomFrame ZoomModel::stepStack(const WorkspaceStack &stack, const CameraStep &step)
{
    OutputCamera &camera = m_cameras[stack.output];
    if (m_phase == ZoomPhase::Rest) {
        camera.valid = false;
        return {m_u, step.z, step.t, derivedCamera(stack)};
    }
    if (!camera.valid) {
        camera.position = derivedCamera(stack);
        camera.valid = true;
    }
    if (m_phase == ZoomPhase::AwaitingKdeRest) {
        camera.position = alignedCamera(stack);
    } else if (m_phase == ZoomPhase::Direct) {
        directCamera(stack, camera, step);
    } else if (m_phase == ZoomPhase::Settling) {
        settleCamera(stack, camera);
    }
    camera.previousT = step.t;
    return {m_u, step.z, step.t, camera.position};
}

void ZoomModel::updateCameras(const QList<WorkspaceStack> &stacks)
{
    const CameraStep step {bandT(m_u), std::exp(m_u), bandT(m_previousU), std::exp(m_previousU)};
    m_frames.clear();
    for (const WorkspaceStack &stack : stacks) {
        m_frames.insert(stack.output, stepStack(stack, step));
    }
    m_settleFresh = false;
}

}
