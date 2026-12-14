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
    m_side = m_kdeLog > ZoomEpsilon ? GestureSide::Magnifier : (m_u < -ZoomEpsilon ? GestureSide::Overview : GestureSide::Undecided);
    m_displacement = 0;
    m_base = 0;
    m_carry = 0;
    m_tracker = VelocityTracker();
    m_releasedOutward = false;
    m_lastTime = std::max(m_lastTime, now);
    m_chosenLanding.reset();
    m_explicitLanding.reset();
    m_pointerLanding = false;
}

void ZoomModel::pinchTo(double scale, const ZoomFocus &focus, Anim::Duration now)
{
    if (m_phase != ZoomPhase::Direct && m_phase != ZoomPhase::AwaitingKdeRest) {
        return;
    }
    m_focus = focus;
    if (defer([this, scale, focus, now] { pinchTo(scale, focus, now); })) {
        return;
    }
    applyDisplacement(std::log(std::max(scale, ZoomEpsilon)), now);
}

void ZoomModel::scrollBy(double dy, Anim::Duration now)
{
    if (m_phase != ZoomPhase::Direct && m_phase != ZoomPhase::AwaitingKdeRest) {
        return;
    }
    if (defer([this, dy, now] { scrollBy(dy, now); })) {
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
    if (delta < -ZoomEpsilon) {
        m_chosenLanding.reset();
    }
    m_u = u;
    m_tracker.push(delta, now);
}

void ZoomModel::applyDisplacement(double displacement, Anim::Duration now)
{
    now = std::max(now, m_lastTime);
    m_lastTime = now;
    m_displacement = displacement;
    const double position = m_start + displacement;
    if (m_side == GestureSide::Overview) {
        showOverviewSide(position - m_base, now);
        return;
    }
    emitSteps(displacement);
    if (m_kdeLog > ZoomEpsilon) {
        m_side = GestureSide::Magnifier;
    }
    if (m_side == GestureSide::Magnifier) {
        m_phase = ZoomPhase::Direct;
        setShown(rubberAbove(position - m_kdeLog), now);
        return;
    }
    const double raw = position - m_base;
    if (raw >= -ZoomEpsilon) {
        setShown(rubberAbove(raw), now);
        return;
    }
    if (m_kdeBusy) {
        m_phase = ZoomPhase::AwaitingKdeRest;
        setShown(0.0, now);
        return;
    }
    m_side = GestureSide::Overview;
    showOverviewSide(raw, now);
}

void ZoomModel::showOverviewSide(double raw, Anim::Duration now)
{
    if (raw >= 0.0) {
        stopAtOne(now);
        return;
    }
    setShown(raw >= uFloor() ? raw : rubberBelow(uFloor() - raw), now);
}

void ZoomModel::stopAtOne(Anim::Duration now)
{
    setShown(0.0, now);
    m_pointerLanding = !m_chosenLanding;
    startSettle(SettleKind::Workspace, 0.0, 0.0, now);
}

void ZoomModel::armDetent(int direction, Anim::Duration inputTime)
{
    m_detentTime = inputTime;
    m_detentDirection = direction;
}

bool ZoomModel::heldAtOne(int direction, Anim::Duration inputTime)
{
    if (!m_detentTime || direction != m_detentDirection) {
        return false;
    }
    if (inputTime - *m_detentTime >= m_kdeStepTime) {
        m_detentTime.reset();
        return false;
    }
    m_detentTime = inputTime;
    return true;
}

void ZoomModel::kdeActivityChanged(bool active, Anim::Duration now)
{
    m_kdeBusy = active;
    if (active || m_phase != ZoomPhase::AwaitingKdeRest) {
        return;
    }
    if (defer([this, now] { kdeActivityChanged(false, now); })) {
        return;
    }
    if (m_device == ZoomDevice::Wheel || std::exchange(m_releasedOutward, false)) {
        const double velocity = -std::log(m_kdeStep) / Anim::toSeconds(m_kdeStepTime);
        startSettle(SettleKind::Overview, 0.0, velocity, now);
        return;
    }
    m_base = m_start + m_displacement;
    m_phase = ZoomPhase::Direct;
}

void ZoomModel::endDirect(Anim::Duration now)
{
    if (m_phase == ZoomPhase::AwaitingKdeRest) {
        if (defer([this, now] { endDirect(now); })) {
            return;
        }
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
    if (defer([this, now] { endDirect(now); })) {
        return;
    }
    const double velocity = m_tracker.velocity();
    const double projected = m_u + velocity * Anim::toSeconds(m_settings.projection);
    if (m_kdeLog > ZoomEpsilon || m_u > -ZoomEpsilon) {
        startSettle(SettleKind::Workspace, 0.0, velocity, now);
    } else if (m_u > uOverview()) {
        startSettle(projected < uOverview() / 2.0 ? SettleKind::Overview : SettleKind::Workspace, 0.0, velocity, now);
    } else if (m_u < uFloor() - ZoomEpsilon) {
        startSettle(SettleKind::Floor, 0.0, velocity, now);
    } else {
        restHere();
    }
}

void ZoomModel::notch(int direction, Anim::Duration now, Anim::Duration inputTime)
{
    const double base = m_phase == ZoomPhase::Settling ? m_settleTo : m_u;
    const bool inOverview = base < -ZoomEpsilon;
    if (m_phase == ZoomPhase::AwaitingKdeRest) {
        m_phase = ZoomPhase::Rest;
        return;
    }
    if (!inOverview && m_kdeLog <= ZoomEpsilon && heldAtOne(direction, inputTime)) {
        return;
    }
    const double velocity = m_spring ? m_spring->velocityAt(now) : 0.0;
    if (direction > 0) {
        notchIn(base, inOverview, velocity, now, inputTime);
    } else {
        notchOut(base, velocity, now, inputTime);
    }
}

void ZoomModel::notchIn(double base, bool inOverview, double velocity, Anim::Duration now, Anim::Duration inputTime)
{
    if (inOverview) {
        if (base < uOverview() - ZoomEpsilon) {
            startSettle(SettleKind::Value, std::min(base + kdeStepLog(), uOverview()), velocity, now);
        } else {
            m_pointerLanding = true;
            armDetent(1, inputTime);
            startSettle(SettleKind::Workspace, 0.0, velocity, now);
        }
    } else if (m_settings.magnifier) {
        m_kdeLog += std::log(m_kdeStep);
        m_kdeOut.push_back(std::exp(m_kdeLog));
        m_kdeBusy = true;
    }
}

void ZoomModel::notchOut(double base, double velocity, Anim::Duration now, Anim::Duration inputTime)
{
    if (m_kdeLog > ZoomEpsilon) {
        m_kdeLog = snappedToOne(m_kdeLog - std::log(m_kdeStep));
        m_kdeOut.push_back(std::exp(m_kdeLog));
        m_kdeBusy = true;
        if (m_kdeLog <= ZoomEpsilon) {
            armDetent(-1, inputTime);
        }
        return;
    }
    if (m_kdeBusy) {
        m_phase = ZoomPhase::AwaitingKdeRest;
        m_device = ZoomDevice::Wheel;
        return;
    }
    if (base > uOverview() + ZoomEpsilon) {
        startSettle(SettleKind::Overview, 0.0, velocity, now);
    } else {
        startSettle(SettleKind::Value, std::max(base - kdeStepLog(), uFloor()), velocity, now);
    }
}

void ZoomModel::wheel(double units, const ZoomFocus &focus, const KdeState &kde, Anim::Duration now, Anim::Duration inputTime)
{
    if (m_phase != ZoomPhase::AwaitingKdeRest) {
        adoptKde(kde);
    }
    m_focus = focus;
    if (defer([this, units, focus, kde, now, inputTime] { wheel(units, focus, kde, now, inputTime); })) {
        return;
    }
    if (m_wheelAccumulator * units < 0) {
        m_wheelAccumulator = 0;
    }
    m_wheelAccumulator += units;
    while (std::abs(m_wheelAccumulator) >= NotchUnits) {
        const int direction = m_wheelAccumulator > 0 ? 1 : -1;
        m_wheelAccumulator -= direction * NotchUnits;
        notch(direction, now, inputTime);
    }
}

}
