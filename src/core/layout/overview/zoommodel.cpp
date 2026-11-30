#include "layout/overview/zoommodel.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace Konveyor::Layout
{

ZoomSettings zoomSettingsFrom(const Config::Config &config)
{
    ZoomSettings settings;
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

double ZoomModel::uOverview() const
{
    return m_limits ? std::log(m_limits->overview) : 0.0;
}

double ZoomModel::uFloor() const
{
    return m_limits ? std::log(m_limits->floor) : 0.0;
}

double ZoomModel::bandT(double u) const
{
    return m_limits ? std::clamp(u / uOverview(), 0.0, 1.0) : 0.0;
}

double ZoomModel::rubberAbove(double over) const
{
    return m_settings.rubberStrength * std::log(1.0 + 4.0 * std::max(over, 0.0));
}

double ZoomModel::rubberBelow(double under) const
{
    return uFloor() - m_settings.rubberStrength * std::log(1.0 + 4.0 * std::max(under, 0.0));
}

double ZoomModel::kdeStepLog() const
{
    if (!(m_kdeStep > 1.0)) {
        throw std::invalid_argument("zooming the overview by wheel needs a KDE Zoom step above 1");
    }
    return std::log(m_kdeStep);
}

ZoomState ZoomModel::state() const
{
    return {m_u, std::exp(m_u), bandT(m_u), m_phase, m_target, std::exp(m_kdeLog)};
}

std::optional<ZoomLimits> ZoomModel::limits() const
{
    return m_limits;
}

std::optional<SettleSpan> ZoomModel::settleSpan() const
{
    if (m_phase != ZoomPhase::Settling || !m_spring) {
        return std::nullopt;
    }
    return SettleSpan {m_settleFrom, m_settleTo, m_settleKeyed};
}

bool ZoomModel::isActive() const
{
    return m_phase != ZoomPhase::Rest || m_u < -ZoomEpsilon || std::abs(m_carry) > ZoomEpsilon || m_pendingLanding || animating();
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

std::optional<ReturnWorkspace> ZoomModel::takeLanding()
{
    return std::exchange(m_pendingLanding, std::nullopt);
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

void ZoomModel::setFocus(const ZoomFocus &focus)
{
    m_focus = focus;
}

void ZoomModel::setFocusedWindows(const QHash<QString, WindowId> &focused)
{
    m_focusedWindows = focused;
}

void ZoomModel::setSettings(const ZoomSettings &settings, Anim::Duration now)
{
    m_settings = settings;
    if (m_phase == ZoomPhase::Settling) {
        startSettle(m_settleKind, m_settleValue, m_spring ? m_spring->velocityAt(now) : 0.0, now, m_settleKeyed);
    }
}

void ZoomModel::setReturn(const ReturnWorkspace &target)
{
    m_explicitLanding = target;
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
    m_explicitLanding.reset();
    m_chosenLanding.reset();
    m_pendingLanding.reset();
    m_pointerLanding = false;
    m_deferred.clear();
    m_focus = {};
    m_kdeOut.clear();
}

bool ZoomModel::defer(std::function<void()> operation)
{
    if (m_limits) {
        return false;
    }
    m_deferred.push_back(std::move(operation));
    return true;
}

void ZoomModel::refreshLimits(const QList<WorkspaceStack> &stacks)
{
    if (m_focus.output.isEmpty()) {
        if (!m_deferred.empty() || m_phase != ZoomPhase::Rest || m_u != 0.0) {
            throw std::logic_error("the zoom has no focused output: call setFocus before zooming");
        }
        return;
    }
    m_limits = zoomLimits(stacks, m_focus.output);
    std::vector<std::function<void()>> operations = std::exchange(m_deferred, {});
    for (const std::function<void()> &operation : operations) {
        operation();
    }
}

double ZoomModel::settleTarget(SettleKind kind, double value) const
{
    switch (kind) {
    case SettleKind::Workspace:
        return 0.0;
    case SettleKind::Overview:
        return uOverview();
    case SettleKind::Floor:
        return uFloor();
    case SettleKind::Value:
        return value;
    }
    return 0.0;
}

void ZoomModel::startSettle(SettleKind kind, double value, double velocity, Anim::Duration now, bool keyed)
{
    m_settleKeyed = keyed;
    m_settleKind = kind;
    m_settleValue = value;
    m_target = kind == SettleKind::Workspace ? ZoomTarget::Workspace : ZoomTarget::Overview;
    m_settleFrom = m_u;
    m_settleTo = settleTarget(kind, value);
    m_settleFresh = true;
    if (m_settleTo < -ZoomEpsilon) {
        m_chosenLanding.reset();
    }
    m_phase = ZoomPhase::Settling;
    if (!m_settings.animate || std::abs(m_settleTo - m_u) < ZoomEpsilon) {
        m_spring.reset();
        m_u = m_settleTo;
        finishRest();
        return;
    }
    m_lastTime = std::max(m_lastTime, now);
    m_spring = Anim::Animation(m_clock, m_u, m_settleTo, velocity, m_settings.spring);
}

void ZoomModel::finishRest()
{
    m_phase = ZoomPhase::Rest;
    m_spring.reset();
    m_u = m_settleTo;
    m_settledNow = true;
    restHere();
}

void ZoomModel::restHere()
{
    m_phase = ZoomPhase::Rest;
    m_rest = std::abs(m_u) < ZoomEpsilon ? RestKind::Workspace : RestKind::Overview;
    m_u = m_rest == RestKind::Workspace ? 0.0 : m_u;
    m_target = m_rest == RestKind::Workspace ? ZoomTarget::Workspace : ZoomTarget::Overview;
}

void ZoomModel::zoomTo(ZoomTarget target, Anim::Duration now)
{
    if (defer([this, target, now] { zoomTo(target, now); })) {
        return;
    }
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
        m_chosenLanding.reset();
        m_pointerLanding = false;
    }
    const double velocity = m_spring ? m_spring->velocityAt(now) : 0.0;
    startSettle(target == ZoomTarget::Overview ? SettleKind::Overview : SettleKind::Workspace, 0.0, velocity, now, true);
}

void ZoomModel::stepSettle(Anim::Duration now)
{
    if (m_phase != ZoomPhase::Settling || !m_spring) {
        return;
    }
    if (m_spring->isFinished() && m_clock.now() >= now) {
        finishRest();
        return;
    }
    m_u = m_spring->valueAt(now);
    if (m_spring->isFinished()) {
        finishRest();
    }
}

void ZoomModel::conformToLimits(Anim::Duration now)
{
    if (m_phase == ZoomPhase::Rest && m_rest == RestKind::Overview) {
        if (m_u > uOverview() + ZoomEpsilon) {
            m_u = uOverview();
        } else if (m_u < uFloor() - ZoomEpsilon) {
            startSettle(SettleKind::Floor, 0.0, 0.0, now);
        }
        return;
    }
    const bool bound = m_settleKind == SettleKind::Overview || m_settleKind == SettleKind::Floor;
    if (m_phase == ZoomPhase::Settling && bound && std::abs(settleTarget(m_settleKind, 0.0) - m_settleTo) > ZoomEpsilon) {
        startSettle(m_settleKind, 0.0, m_spring ? m_spring->velocityAt(now) : 0.0, now, m_settleKeyed);
    }
}

void ZoomModel::resolveLanding(const QList<WorkspaceStack> &stacks)
{
    if (m_phase != ZoomPhase::Rest || m_rest != RestKind::Workspace || m_pendingLanding) {
        return;
    }
    const std::optional<ReturnWorkspace> landing = m_explicitLanding ? m_explicitLanding : m_chosenLanding;
    m_explicitLanding.reset();
    m_chosenLanding.reset();
    m_pointerLanding = false;
    if (!landing) {
        return;
    }
    const auto stack = std::ranges::find(stacks, landing->output, &WorkspaceStack::output);
    if (stack == stacks.cend() || landing->row < 0 || landing->row >= stack->workspaces.size()) {
        throw std::invalid_argument(
            "the zoom landing row " + std::to_string(landing->row) + " does not exist on " + landing->output.toStdString());
    }
    if (landing->row != stack->activeIndex - 1) {
        m_pendingLanding = landing;
    }
}

void ZoomModel::choosePointerLanding(const QList<WorkspaceStack> &stacks)
{
    if (!m_pointerLanding) {
        return;
    }
    m_pointerLanding = false;
    const auto camera = m_cameras.constFind(m_focus.output);
    const auto stack = std::ranges::find(stacks, m_focus.output, &WorkspaceStack::output);
    if (!m_chosenLanding && camera != m_cameras.constEnd() && camera->valid && stack != stacks.cend()) {
        chooseLanding(*stack, camera->position, std::exp(m_previousU));
    }
}

void ZoomModel::evaluate(Anim::Duration now, const QList<WorkspaceStack> &stacks)
{
    now = std::max(now, m_lastTime);
    m_lastTime = now;
    refreshLimits(stacks);
    if (m_limits) {
        conformToLimits(now);
    }
    choosePointerLanding(stacks);
    stepSettle(now);
    resolveLanding(stacks);
    updateCameras(stacks, now);
    m_previousU = m_u;
}

}
