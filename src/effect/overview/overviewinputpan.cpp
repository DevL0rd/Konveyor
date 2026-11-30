#include "overview/overviewinput.h"

#include <input_event.h>

namespace Konveyor
{

namespace
{

constexpr double NotchUnits = 120.0;
constexpr double DeltaPerNotch = 15.0;
constexpr double NotchViewFraction = 0.2;

}

bool OverviewInteraction::axis(const KWin::PointerAxisEvent &event)
{
    if (!m_hits.shown()) {
        return false;
    }
    if (m_hits.isOverlayAt(event.position) && !m_fingerPanning) {
        return event.modifiersRelevantForGlobalShortcuts != Qt::NoModifier;
    }
    if (m_press) {
        return true;
    }
    return event.source == KWin::PointerAxisSource::Finger ? fingerPan(event) : wheelPan(event);
}

bool OverviewInteraction::wheelPan(const KWin::PointerAxisEvent &event)
{
    const double units = event.deltaV120 != 0 ? event.deltaV120 : event.delta * (NotchUnits / DeltaPerNotch);
    if (units == 0.0) {
        return true;
    }
    const std::optional<CanvasPick> pick = m_hits.pickAt(event.position);
    if (!pick) {
        return true;
    }
    const bool shifted = event.modifiersRelevantForGlobalShortcuts.testFlag(Qt::ShiftModifier);
    const double distance = units / NotchUnits * NotchViewFraction * pick->stack.workArea.height() / pick->view.zoom;
    QPointF camera = baseCamera(*pick);
    if (event.orientation == Qt::Horizontal || shifted) {
        camera.rx() += distance;
    } else {
        camera.ry() += distance;
    }
    followTo(pick->stack.output, camera);
    return true;
}

bool OverviewInteraction::fingerPan(const KWin::PointerAxisEvent &event)
{
    if (event.delta == 0.0) {
        if (std::exchange(m_fingerPanning, false)) {
            m_controls.releasePan();
        }
        return true;
    }
    const std::optional<CanvasPick> pick = m_hits.pickAt(event.position);
    if (!pick) {
        return true;
    }
    m_follow.reset();
    m_fingerPanning = true;
    const QPointF delta = event.orientation == Qt::Horizontal ? QPointF(-event.delta, 0) : QPointF(0, -event.delta);
    m_controls.pan(pick->stack.output, delta);
    return true;
}

}
