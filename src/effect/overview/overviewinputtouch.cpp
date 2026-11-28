#include "overview/overviewinput.h"

#include "layout/gestures/gesturerouter.h"

#include <QGuiApplication>
#include <QLineF>
#include <QStyleHints>

#include <cmath>

namespace Konveyor
{

void OverviewInteraction::dropTouch()
{
    m_touch.reset();
    endSwipes();
}

bool OverviewInteraction::touchDown(qint32 id, const QPointF &position, qint64 timestampMs)
{
    if (!m_hits.shown()) {
        return false;
    }
    const bool first = m_touches.isEmpty();
    std::optional<OverviewHit> hit = m_hits.hit(position);
    if (first && (!hit || hit->kind == HitKind::Overlay)) {
        return false;
    }
    if (!hit) {
        return true;
    }
    m_touches.insert(id);
    if (host().gestures.touchDown(id, position, timestampMs, hit->output)) {
        host().changeEngine();
    }
    if (first) {
        m_touch = Touch {id, position, position, *hit, std::nullopt};
    } else {
        dropTouch();
    }
    return true;
}

bool OverviewInteraction::touchMotion(qint32 id, const QPointF &position, qint64 timestampMs)
{
    if (!m_touches.contains(id)) {
        return false;
    }
    if (host().gestures.touchMotion(id, position, timestampMs)) {
        host().changeEngine();
        dropTouch();
    } else if (m_touch && m_touch->id == id) {
        touchPanTo(*m_touch, position, timestampMs);
    }
    return true;
}

bool OverviewInteraction::touchUp(qint32 id, qint64 timestampMs)
{
    if (!m_touches.remove(id)) {
        return false;
    }
    const bool routed = host().gestures.touchUp(id, timestampMs);
    if (routed) {
        host().changeEngine();
    }
    if (m_touch && m_touch->id == id) {
        const Touch touch = *m_touch;
        dropTouch();
        if (!touch.axis && !routed) {
            click(touch.hit);
        }
    }
    return true;
}

void OverviewInteraction::touchCancel()
{
    dropTouch();
    m_touches.clear();
}

void OverviewInteraction::touchPanTo(Touch &touch, const QPointF &position, qint64 timestampMs)
{
    if (!touch.axis) {
        if (QLineF(touch.start, position).length() < QGuiApplication::styleHints()->startDragDistance()) {
            return;
        }
        const QPointF travel = position - touch.start;
        const Axis axis = std::abs(travel.x()) >= std::abs(travel.y()) ? Axis::Horizontal : Axis::Vertical;
        const std::optional<StackPick> pick = m_hits.pickOf(touch.hit.output);
        if (!pick) {
            return;
        }
        beginSwipe(axis, *pick, touch.hit.row, swipeScale(axis, *pick));
        touch.axis = axis;
        touch.last = touch.start;
    }
    const QPointF delta = position - touch.last;
    touch.last = position;
    feedSwipe(*touch.axis, -(*touch.axis == Axis::Horizontal ? delta.x() : delta.y()), timestampMs);
}

}
