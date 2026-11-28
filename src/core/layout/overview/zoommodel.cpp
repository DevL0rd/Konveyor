#include "layout/overview/zoommodel.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace Konveyor::Layout
{

ZoomSettings zoomSettingsFrom(const Config::Config &config)
{
    ZoomSettings settings;
    settings.overviewZoom = config.overview.zoom;
    settings.look = {config.overview.cardGap, config.overview.cardRadius, config.overview.backdropDim};
    settings.magnifier = config.zoom.magnifier;
    settings.touchpadSpeed = config.zoom.touchpadSpeed;
    settings.spring = config.animations.overviewZoom;
    settings.animate = config.animations.enabled && !config.animations.reduceMotion;
    return settings;
}

ZoomModel::ZoomModel(const Anim::Clock &clock, const ZoomSettings &settings)
    : m_clock(clock)
    , m_settings(settings)
{ }

double ZoomModel::bandT(double u) const
{
    return std::clamp(u / uOverview(), 0.0, 1.0);
}

double ZoomModel::rubberAbove(double over) const
{
    return m_settings.rubberStrength * std::log(1.0 + 4.0 * std::max(over, 0.0));
}

double ZoomModel::rubberBelow(double under) const
{
    return uOverview() - m_settings.rubberStrength * std::log(1.0 + 4.0 * std::max(under, 0.0));
}

ZoomState ZoomModel::state() const
{
    return {m_u, std::exp(m_u), bandT(m_u), m_phase, m_target, std::exp(m_kdeLog)};
}

bool ZoomModel::isActive() const
{
    return m_phase != ZoomPhase::Rest || m_u < -ZoomEpsilon || std::abs(m_carry) > ZoomEpsilon;
}

std::optional<ZoomFrame> ZoomModel::frame(const QString &output) const
{
    const auto found = m_frames.constFind(output);
    return found == m_frames.constEnd() ? std::nullopt : std::optional<ZoomFrame>(*found);
}

std::vector<double> ZoomModel::takeMagnifierTargets()
{
    return std::exchange(m_kdeOut, {});
}

std::optional<ReturnWorkspace> ZoomModel::takeReturnToActivate()
{
    if (m_returnReported || !m_return) {
        return std::nullopt;
    }
    m_returnReported = true;
    return m_return;
}

void ZoomModel::adoptKde(const KdeState &kde)
{
    if (m_settings.magnifier && (!(kde.step > 1.0) || kde.stepTime <= Anim::Duration::zero())) {
        throw std::invalid_argument("KDE Zoom step and step time must be positive, with a step above 1");
    }
    m_kdeStep = kde.step;
    m_kdeStepTime = kde.stepTime;
    m_kdeLog = std::log(std::max(kde.target, 1.0));
    m_kdeLogStart = m_kdeLog;
    m_kdeBusy = kde.active;
}

void ZoomModel::setSettings(const ZoomSettings &settings, Anim::Duration now)
{
    m_settings = settings;
    if (m_phase == ZoomPhase::Settling) {
        startSettle(m_target, m_spring ? m_spring->velocityAt(now) : 0.0, now);
    } else if (m_phase == ZoomPhase::Rest && m_rest == RestKind::Overview) {
        m_u = uOverview();
    }
}

void ZoomModel::setReturn(const ReturnWorkspace &target)
{
    m_explicitReturn = target;
}

void ZoomModel::reset()
{
    m_phase = ZoomPhase::Rest;
    m_target = ZoomTarget::Workspace;
    m_rest = RestKind::Workspace;
    m_u = 0;
    m_previousU = 0;
    m_carry = 0;
    m_releasedOutward = false;
    m_spring.reset();
    m_cameras.clear();
    m_frames.clear();
    m_explicitReturn.reset();
    m_return.reset();
    m_returnChosen = false;
    m_returnReported = true;
    m_kdeOut.clear();
}

void ZoomModel::startSettle(ZoomTarget target, double velocity, Anim::Duration now)
{
    m_target = target;
    m_settleFrom = m_u;
    m_settleTo = target == ZoomTarget::Overview ? uOverview() : 0.0;
    m_settleFresh = true;
    if (!m_settings.animate || std::abs(m_settleTo - m_u) < ZoomEpsilon) {
        m_spring.reset();
        m_phase = ZoomPhase::Settling;
        m_u = m_settleTo;
        finishRest(target);
        return;
    }
    m_lastTime = std::max(m_lastTime, now);
    m_spring = Anim::Animation(m_clock, m_u, m_settleTo, velocity, m_settings.spring);
    m_phase = ZoomPhase::Settling;
}

void ZoomModel::finishRest(ZoomTarget target)
{
    m_phase = ZoomPhase::Rest;
    m_target = target;
    m_spring.reset();
    m_u = target == ZoomTarget::Overview ? uOverview() : 0.0;
    m_rest = target == ZoomTarget::Overview ? RestKind::Overview : RestKind::Workspace;
    if (target == ZoomTarget::Workspace) {
        m_cameras.clear();
        m_explicitReturn.reset();
    }
}

void ZoomModel::zoomTo(ZoomTarget target, Anim::Duration now)
{
    if (m_phase == ZoomPhase::Direct || m_phase == ZoomPhase::AwaitingKdeRest) {
        m_phase = ZoomPhase::Rest;
        m_releasedOutward = false;
    }
    if (m_phase == ZoomPhase::Rest
        && ((target == ZoomTarget::Overview && m_rest == RestKind::Overview)
            || (target == ZoomTarget::Workspace && m_rest == RestKind::Workspace && m_u == 0.0))) {
        return;
    }
    if (target == ZoomTarget::Workspace && (m_phase != ZoomPhase::Settling || m_target != ZoomTarget::Workspace)) {
        m_returnChosen = false;
    }
    const double velocity = m_spring ? m_spring->velocityAt(now) : 0.0;
    startSettle(target, velocity, now);
}

void ZoomModel::stepSettle(Anim::Duration now)
{
    if (m_phase != ZoomPhase::Settling) {
        return;
    }
    if (!m_spring) {
        return;
    }
    if (m_spring->isFinished() && m_clock.now() >= now) {
        m_u = m_settleTo;
        finishRest(m_target);
        return;
    }
    m_u = m_spring->valueAt(now);
    if (m_spring->isFinished()) {
        finishRest(m_target);
    }
}

void ZoomModel::evaluate(Anim::Duration now, const QList<WorkspaceStack> &stacks)
{
    now = std::max(now, m_lastTime);
    m_lastTime = now;
    stepSettle(now);
    updateCameras(stacks);
    m_previousU = m_u;
}

}
