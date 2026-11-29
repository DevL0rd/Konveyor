#include "overview/overviewinput.h"

#include "layout/gestures/gesturerouter.h"

#include <QGuiApplication>
#include <QLineF>
#include <QStyleHints>

namespace Konveyor
{

void OverviewInteraction::dropTouch()
{
    if (m_touch && m_touch->panning) {
        m_controls.releasePan();
    }
    m_touch.reset();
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
    if (host().gestures.touchDown(id, position, timestampMs, hit->output, Layout::TouchScope::Overview)) {
        host().scheduleFlush();
    }
    if (first) {
        m_touch = Touch {id, position, position, *hit, false};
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
        host().scheduleFlush();
        dropTouch();
    } else if (m_touch && m_touch->id == id) {
        touchPanTo(*m_touch, position);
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
        host().scheduleFlush();
    }
    if (m_touch && m_touch->id == id) {
        const Touch touch = *m_touch;
        dropTouch();
        if (!touch.panning && !routed) {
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

void OverviewInteraction::touchPanTo(Touch &touch, const QPointF &position)
{
    if (!touch.panning) {
        if (touch.hit.kind == HitKind::Chevron
            || QLineF(touch.start, position).length() < QGuiApplication::styleHints()->startDragDistance()) {
            return;
        }
        m_follow.reset();
        touch.panning = true;
        touch.last = touch.start;
    }
    const QPointF delta = position - touch.last;
    touch.last = position;
    m_controls.pan(touch.hit.output, delta);
}

}
