#include "layout/overview/zoommodel.h"

#include <QLineF>

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace Konveyor::Layout
{

namespace
{

double axisVelocity(const std::optional<Anim::Animation> &animation, Anim::Duration now)
{
    return animation ? animation->velocityAt(now) : 0.0;
}

}

bool ZoomModel::animating() const
{
    for (const OutputCamera &camera : m_cameras) {
        if (camera.animX || camera.animY || camera.dragging || camera.released) {
            return true;
        }
    }
    return false;
}

void ZoomModel::pan(const QString &output, QPointF screenDelta, Anim::Duration now)
{
    const auto found = m_cameras.find(output);
    if (m_phase != ZoomPhase::Rest || m_rest != RestKind::Overview || found == m_cameras.end() || !found->valid) {
        return;
    }
    OutputCamera &camera = *found;
    if (!camera.dragging) {
        camera.dragging = true;
        camera.dragFrom = camera.position;
        camera.released = false;
        camera.trackX = VelocityTracker();
        camera.trackY = VelocityTracker();
        camera.animX.reset();
        camera.animY.reset();
    }
    camera.position -= screenDelta / std::exp(m_u);
    camera.trackX.push(screenDelta.x(), now);
    camera.trackY.push(screenDelta.y(), now);
}

void ZoomModel::releasePan(Anim::Duration now)
{
    for (OutputCamera &camera : m_cameras) {
        if (camera.dragging) {
            camera.trackX.push(0.0, now);
            camera.trackY.push(0.0, now);
            camera.dragging = false;
            camera.released = true;
            camera.releaseVelocity = QPointF(camera.trackX.velocity(), camera.trackY.velocity());
        }
    }
}

void ZoomModel::follow(const QString &output, QPointF canvasCamera)
{
    const auto found = m_cameras.find(output);
    if (m_phase != ZoomPhase::Rest || m_rest != RestKind::Overview || found == m_cameras.end() || !found->valid) {
        return;
    }
    found->dragging = false;
    found->released = false;
    found->goal = canvasCamera;
}

QPointF ZoomModel::cameraGoal(const QString &output) const
{
    const auto found = m_cameras.constFind(output);
    if (found == m_cameras.constEnd() || !found->valid) {
        throw std::logic_error("the overview has no camera on " + output.toStdString());
    }
    if (found->goal) {
        return *found->goal;
    }
    return QPointF(found->animX ? found->animX->to() : found->position.x(), found->animY ? found->animY->to() : found->position.y());
}

void ZoomModel::moveCamera(OutputCamera &camera, const QPointF &target, const QPointF &velocity)
{
    camera.animX.reset();
    camera.animY.reset();
    if (!m_settings.animate) {
        camera.position = target;
        return;
    }
    if (std::abs(target.x() - camera.position.x()) > ZoomEpsilon) {
        camera.animX = Anim::Animation(m_clock, camera.position.x(), target.x(), velocity.x(), m_settings.spring);
    } else {
        camera.position.setX(target.x());
    }
    if (std::abs(target.y() - camera.position.y()) > ZoomEpsilon) {
        camera.animY = Anim::Animation(m_clock, camera.position.y(), target.y(), velocity.y(), m_settings.spring);
    } else {
        camera.position.setY(target.y());
    }
}

void ZoomModel::startMomentum(const WorkspaceStack &stack, OutputCamera &camera)
{
    const double zoom = std::exp(m_u);
    camera.released = false;
    camera.position = boundCameraFrom(stack, canvasView(stack, camera.position, zoom), m_settings.rubberStrength, camera.dragFrom);
    const QPointF velocity = -camera.releaseVelocity / zoom;
    const QPointF projected = camera.position + velocity * Anim::toSeconds(m_settings.projection);
    moveCamera(camera, boundCameraFrom(stack, canvasView(stack, projected, zoom), 0.0, camera.dragFrom), velocity);
}

void ZoomModel::keepInBounds(const WorkspaceStack &stack, OutputCamera &camera, Anim::Duration now)
{
    const CanvasView view = canvasView(stack, cameraGoal(stack.output), std::exp(m_u));
    const QPointF bounded = containCamera(stack, view);
    if (QLineF(bounded, view.camera).length() > ZoomEpsilon) {
        moveCamera(camera, bounded, QPointF(axisVelocity(camera.animX, now), axisVelocity(camera.animY, now)));
    }
}

void ZoomModel::restCameraStep(const WorkspaceStack &stack, OutputCamera &camera, Anim::Duration now)
{
    if (camera.released) {
        startMomentum(stack, camera);
    }
    for (std::optional<Anim::Animation> *animation : {&camera.animX, &camera.animY}) {
        if (!*animation) {
            continue;
        }
        const bool finished = (*animation)->isFinished();
        const double value = finished ? (*animation)->to() : (*animation)->valueAt(now);
        (animation == &camera.animX ? camera.position.rx() : camera.position.ry()) = value;
        if (finished) {
            animation->reset();
        }
    }
    if (camera.goal) {
        const CanvasView view = canvasView(stack, *std::exchange(camera.goal, std::nullopt), std::exp(m_u));
        moveCamera(camera, boundCameraFrom(stack, view, 0.0, camera.position),
            QPointF(axisVelocity(camera.animX, now), axisVelocity(camera.animY, now)));
    } else if (!camera.dragging && !stack.dragged) {
        keepInBounds(stack, camera, now);
    }
}

}
