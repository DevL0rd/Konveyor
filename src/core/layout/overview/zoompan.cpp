#include "layout/overview/zoommodel.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace Konveyor::Layout
{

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
    moveCamera(*found, canvasCamera, QPointF());
}

QPointF ZoomModel::cameraGoal(const QString &output) const
{
    const auto found = m_cameras.constFind(output);
    if (found == m_cameras.constEnd() || !found->valid) {
        throw std::logic_error("the overview has no camera on " + output.toStdString());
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
    camera.position = boundCamera(stack, canvasView(stack, camera.position, zoom), m_settings.rubberStrength);
    const QPointF velocity = -camera.releaseVelocity / zoom;
    const QPointF projected = camera.position + velocity * Anim::toSeconds(m_settings.projection);
    moveCamera(camera, boundCamera(stack, canvasView(stack, projected, zoom), 0.0), velocity);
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
}

}
