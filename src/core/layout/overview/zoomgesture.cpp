#include "layout/overview/zoommodel.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Konveyor::Layout
{

namespace
{

constexpr double NotchUnits = 120.0;

double snappedToOne(double magnificationLog)
{
    return magnificationLog < ZoomEpsilon ? 0.0 : magnificationLog;
}

}

void ZoomModel::beginDirect(ZoomDevice device, const ZoomFocus &focus, const KdeState &kde, Anim::Duration now)
{
    if (m_phase == ZoomPhase::Rest && m_rest == RestKind::Workspace) {
        m_u = 0;
    }
    m_spring.reset();
    m_phase = ZoomPhase::Direct;
    m_device = device;
    m_focus = focus;
    adoptKde(kde);
    m_start = m_kdeLog > ZoomEpsilon ? m_kdeLog : m_u;
    m_displacement = 0;
    m_base = 0;
    m_carry = 0;
    m_tracker = VelocityTracker();
    m_releasedOutward = false;
    m_lastTime = std::max(m_lastTime, now);
    m_returnChosen = false;
    m_explicitReturn.reset();
}

void ZoomModel::pinchTo(double scale, const ZoomFocus &focus, Anim::Duration now)
{
    if (m_phase != ZoomPhase::Direct && m_phase != ZoomPhase::AwaitingKdeRest) {
        return;
    }
    m_focus = focus;
    applyDisplacement(std::log(std::max(scale, ZoomEpsilon)), now);
}

void ZoomModel::scrollBy(double dy, Anim::Duration now)
{
    if (m_phase != ZoomPhase::Direct && m_phase != ZoomPhase::AwaitingKdeRest) {
        return;
    }
    applyDisplacement(m_displacement - dy * m_settings.touchpadSpeed, now);
}

void ZoomModel::emitSteps(double displacement)
{
    if (!m_settings.magnifier) {
        return;
    }
    const double step = std::log(m_kdeStep);
    const double position = m_start + displacement;
    const double base = m_kdeLogStart > ZoomEpsilon ? m_start : 0.0;
    const double count = position >= base ? std::floor((position - base) / step) : -std::floor((base - position) / step);
    const double want = std::max(0.0, m_kdeLogStart + count * step);
    while (m_kdeLog < want - ZoomEpsilon) {
        m_kdeLog = std::min(m_kdeLog + step, want);
        m_kdeOut.push_back(std::exp(m_kdeLog));
        m_kdeBusy = true;
    }
    while (m_kdeLog > want + ZoomEpsilon) {
        m_kdeLog = snappedToOne(std::max(m_kdeLog - step, want));
        m_kdeOut.push_back(std::exp(m_kdeLog));
        m_kdeBusy = true;
    }
}

void ZoomModel::setShown(double u, Anim::Duration now)
{
    const double delta = u - m_u;
    m_u = u;
    m_tracker.push(delta, now);
}

void ZoomModel::applyDisplacement(double displacement, Anim::Duration now)
{
    now = std::max(now, m_lastTime);
    m_lastTime = now;
    m_displacement = displacement;
    const double before = m_kdeLog;
    emitSteps(displacement);
    const double position = m_start + displacement;
    if (m_kdeLog > ZoomEpsilon) {
        setShown(rubberAbove(position - m_kdeLog), now);
        m_phase = ZoomPhase::Direct;
        return;
    }
    const double raw = position - m_base;
    if (before > ZoomEpsilon && m_kdeBusy && raw < -ZoomEpsilon) {
        m_phase = ZoomPhase::AwaitingKdeRest;
        m_awaitVelocity = m_tracker.velocity();
        setShown(0.0, now);
        return;
    }
    if (m_phase == ZoomPhase::AwaitingKdeRest) {
        return;
    }
    const double under = uOverview() - raw;
    setShown(raw > 0 ? rubberAbove(raw) : (raw >= uOverview() ? raw : rubberBelow(under)), now);
}

void ZoomModel::kdeActivityChanged(bool active, Anim::Duration now)
{
    m_kdeBusy = active;
    if (active || m_phase != ZoomPhase::AwaitingKdeRest) {
        return;
    }
    if (m_device == ZoomDevice::Wheel || std::exchange(m_releasedOutward, false)) {
        const double velocity = -std::log(m_kdeStep) / Anim::toSeconds(m_kdeStepTime);
        startSettle(ZoomTarget::Overview, velocity, now);
        return;
    }
    m_base = m_start + m_displacement;
    m_phase = ZoomPhase::Direct;
}

void ZoomModel::endDirect(Anim::Duration now)
{
    if (m_phase == ZoomPhase::AwaitingKdeRest) {
        if (m_start + m_displacement - m_base < uOverview() / 2.0) {
            m_releasedOutward = true;
            return;
        }
        m_phase = ZoomPhase::Rest;
        m_target = ZoomTarget::Workspace;
        m_u = 0;
        return;
    }
    if (m_phase != ZoomPhase::Direct) {
        return;
    }
    const double velocity = m_tracker.velocity();
    const double projected = m_u + velocity * Anim::toSeconds(m_settings.projection);
    const bool overview = m_kdeLog <= ZoomEpsilon && projected < uOverview() / 2.0;
    startSettle(overview ? ZoomTarget::Overview : ZoomTarget::Workspace, velocity, now);
}

void ZoomModel::notch(int direction, Anim::Duration now)
{
    const bool inOverview = m_u < -ZoomEpsilon || (m_phase == ZoomPhase::Settling && m_target == ZoomTarget::Overview);
    if (m_phase == ZoomPhase::AwaitingKdeRest) {
        m_phase = ZoomPhase::Rest;
        return;
    }
    if (direction > 0) {
        if (inOverview) {
            zoomTo(ZoomTarget::Workspace, now);
        } else if (m_settings.magnifier) {
            m_kdeLog += std::log(m_kdeStep);
            m_kdeOut.push_back(std::exp(m_kdeLog));
            m_kdeBusy = true;
        }
        return;
    }
    if (m_kdeLog > ZoomEpsilon) {
        m_kdeLog = snappedToOne(m_kdeLog - std::log(m_kdeStep));
        m_kdeOut.push_back(std::exp(m_kdeLog));
        m_kdeBusy = true;
        return;
    }
    if (m_kdeBusy) {
        m_phase = ZoomPhase::AwaitingKdeRest;
        m_device = ZoomDevice::Wheel;
        return;
    }
    zoomTo(ZoomTarget::Overview, now);
}

void ZoomModel::wheel(double units, const ZoomFocus &focus, const KdeState &kde, Anim::Duration now)
{
    if (m_phase != ZoomPhase::AwaitingKdeRest) {
        adoptKde(kde);
    }
    m_focus = focus;
    if (m_wheelAccumulator * units < 0) {
        m_wheelAccumulator = 0;
    }
    m_wheelAccumulator += units;
    while (std::abs(m_wheelAccumulator) >= NotchUnits) {
        const int direction = m_wheelAccumulator > 0 ? 1 : -1;
        m_wheelAccumulator -= direction * NotchUnits;
        notch(direction, now);
    }
}

}
