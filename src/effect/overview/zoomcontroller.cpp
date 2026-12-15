#include "overview/zoomcontroller.h"

#include "config/log.h"

#include <core/output.h>
#include <effect/effecthandler.h>
#include <scene/scene.h>
#include <wayland_server.h>
#include <workspace.h>

#include <algorithm>
#include <chrono>
#include <utility>

namespace Konveyor
{

ZoomController::ZoomController(OverviewHost &host)
    : OverviewPart(host)
    , m_clock([this] { return m_raw; })
    , m_model(m_clock, Layout::ZoomSettings {})
    , m_redirect(std::make_unique<KdeOverviewRedirect>(host.effect,
          KdeRedirectHooks {
              [this] { requestOverview(Layout::OverviewRequest::Toggle); },
              [this] { requestOverview(Layout::OverviewRequest::Open); },
              [this](KWin::ElectricBorder border) { return reservesHotCorner(border); },
              [this] {
                  m_bridge.refresh();
                  applySettings();
              },
          }))
{
    host.gestures.setZoomSink(this);
}

ZoomController::~ZoomController() = default;

bool ZoomController::isActive() const
{
    return m_enabled && (m_model.isActive() || !m_commands.empty() || host().claim.held(ClaimOwner::Zoom) || m_kdeSent || m_pendingOpen);
}

bool ZoomController::settling() const
{
    return m_model.state().phase != Layout::ZoomPhase::Rest;
}

void ZoomController::configChanged(const Config::Config &config)
{
    const bool wasEnabled = m_enabled;
    m_enabled = config.overview.enabled;
    m_clock.applyConfig(config.animations);
    m_bridge.refresh();
    if (m_enabled && config.zoom.magnifier && !m_bridge.isUsable()) {
        if (!std::exchange(m_reportedNoMagnifier, true)) {
            qCWarning(lcKonveyor) << "konveyor: KDE Zoom is missing or has no zoomTo, so the magnifier band is off";
        }
    } else {
        m_reportedNoMagnifier = false;
    }
    m_wanted = Layout::zoomSettingsFrom(config);
    applySettings();
    if (wasEnabled && !m_enabled) {
        hardReset();
    }
    m_redirect->setEnabled(m_enabled);
    if (m_enabled) {
        QMetaObject::invokeMethod(m_redirect.get(), &KdeOverviewRedirect::refreshEdges, Qt::QueuedConnection);
    }
}

void ZoomController::applySettings()
{
    Layout::ZoomSettings settings = m_wanted;
    settings.magnifier = settings.magnifier && m_bridge.isUsable();
    if (!(settings == m_model.settings())) {
        m_model.setSettings(settings, m_clock.now());
    }
}

Layout::KdeState ZoomController::kdeState()
{
    if (!m_bridge.isUsable()) {
        return {1.0, false, 1.0, Anim::Duration::zero()};
    }
    if (const std::optional<Layout::KdeState> state = m_bridge.read(std::max(m_framePeriod, m_paintTime))) {
        return *state;
    }
    applySettings();
    return {1.0, false, 1.0, Anim::Duration::zero()};
}

bool ZoomController::refusedNow() const
{
    if (KWin::waylandServer()->isScreenLocked()) {
        qCInfo(lcKonveyor) << "konveyor: the zoom is refused while the screen is locked";
        return true;
    }
    const KWin::Effect *other = KWin::effects->activeFullScreenEffect();
    if (other && other != &host().effect) {
        qCInfo(lcKonveyor) << "konveyor: the zoom is refused while another fullscreen effect is active";
        return true;
    }
    return false;
}

void ZoomController::advanceTime(Anim::Duration zoomTime)
{
    if (m_paused) {
        if (!m_pauseAnchor) {
            m_pauseAnchor = zoomTime;
        }
        m_raw = *m_pauseAnchor - m_pausedTotal;
    } else {
        if (m_pauseAnchor) {
            m_pausedTotal += zoomTime - *m_pauseAnchor;
            m_pauseAnchor.reset();
        }
        m_raw = zoomTime - m_pausedTotal;
        if (m_pauseAt && m_raw >= *m_pauseAt) {
            m_pausedTotal += m_raw - *m_pauseAt;
            m_raw = *std::exchange(m_pauseAt, std::nullopt);
            m_pauseAnchor = zoomTime;
            m_pauseDue = true;
        }
    }
    m_clock.clear();
}

void ZoomController::prePaintScreen(KWin::ScreenPrePaintData &data, Anim::Duration zoomTime)
{
    m_paintStart = std::chrono::steady_clock::now();
    if (!m_enabled) {
        return;
    }
    advanceTime(zoomTime);
    if (m_paused) {
        return;
    }
    const uint refreshRate = data.view ? data.view->refreshRate() : 0;
    m_framePeriod = refreshRate ? Anim::durationFromSeconds(1000.0 / refreshRate) : Anim::Duration::zero();
    const Anim::Duration now = m_clock.now();
    watchKde(now);
    const bool hadCommands = !m_commands.empty();
    while (!m_commands.empty()) {
        const Command command = m_commands.front();
        m_commands.pop_front();
        run(command, now);
    }
    if (hadCommands || m_model.isActive()) {
        evaluate(now);
    }
    m_paused = std::exchange(m_pauseDue, false);
    m_nextFrame = hadCommands || settling() || m_model.animating() || m_kdeSent || m_pendingOpen;
}

void ZoomController::postPaintScreen()
{
    m_paintTime = std::chrono::steady_clock::now() - m_paintStart;
    if (std::exchange(m_nextFrame, false)) {
        KWin::effects->addRepaintFull();
    }
}

void ZoomController::watchKde(Anim::Duration now)
{
    if (!m_kdeSent && !m_pendingOpen && !m_model.awaitingKdeRest()) {
        return;
    }
    const bool active = m_bridge.isUsable() && m_bridge.isActive();
    m_model.kdeActivityChanged(active, now);
    if (active) {
        return;
    }
    m_kdeSent = false;
    if (std::exchange(m_pendingOpen, false)) {
        m_model.zoomTo(Layout::ZoomTarget::Overview, now);
    }
}

void ZoomController::run(const Command &command, Anim::Duration now)
{
    using Kind = Command::Kind;
    switch (command.kind) {
    case Kind::Begin:
    case Kind::Pinch:
    case Kind::Scroll:
    case Kind::End:
    case Kind::Wheel:
        runGesture(command, now);
        break;
    case Kind::Open:
    case Kind::Close:
    case Kind::Toggle:
        runRequest(command, now);
        break;
    case Kind::Pan:
        m_model.pan(command.focus.output, command.vector, now);
        break;
    case Kind::ReleasePan:
        m_model.releasePan(now);
        break;
    case Kind::Follow:
        m_model.follow(command.focus.output, command.vector);
        break;
    }
}

void ZoomController::runGesture(const Command &command, Anim::Duration now)
{
    using Kind = Command::Kind;
    if (command.kind == Kind::Begin || command.kind == Kind::Wheel) {
        m_landWindow.reset();
        m_pendingOpen = false;
        m_model.setFocusedWindows(Layout::focusedWindows(host().readEngine().workspaceStates()));
    }
    switch (command.kind) {
    case Kind::Begin:
        m_direct = !refusedNow();
        if (m_direct) {
            m_model.beginDirect(command.device, command.focus, kdeState(), now);
        }
        break;
    case Kind::Pinch:
        if (m_direct) {
            m_model.pinchTo(command.value, command.focus, now);
        }
        break;
    case Kind::Scroll:
        if (m_direct) {
            m_model.scrollBy(command.value, now);
        }
        break;
    case Kind::End:
        if (std::exchange(m_direct, false)) {
            m_model.endDirect(now);
        }
        break;
    case Kind::Wheel:
        if (!refusedNow()) {
            m_model.wheel(command.value, command.focus, kdeState(), now, command.inputTime);
        }
        break;
    default:
        break;
    }
}

void ZoomController::runRequest(const Command &command, Anim::Duration now)
{
    using Kind = Command::Kind;
    if (m_pauseDelay) {
        m_pauseAt = m_raw + *std::exchange(m_pauseDelay, std::nullopt);
    }
    m_landWindow = command.kind == Kind::Close ? command.window : std::nullopt;
    if (!focusRequest(command)) {
        return;
    }
    if (command.target) {
        m_model.setReturn(*command.target);
    }
    switch (command.kind) {
    case Kind::Open:
        open(now);
        break;
    case Kind::Close:
        m_pendingOpen = false;
        m_model.zoomTo(Layout::ZoomTarget::Workspace, now);
        break;
    default:
        toggle(now);
        break;
    }
}

void ZoomController::open(Anim::Duration now)
{
    if (refusedNow()) {
        return;
    }
    if (kdeState().target > 1.0 + Layout::ZoomEpsilon && m_bridge.zoomTo(1.0)) {
        m_kdeSent = true;
        m_pendingOpen = true;
        return;
    }
    m_model.zoomTo(Layout::ZoomTarget::Overview, now);
}

void ZoomController::toggle(Anim::Duration now)
{
    const Layout::ZoomState state = m_model.state();
    const bool moving = state.phase == Layout::ZoomPhase::Direct || state.phase == Layout::ZoomPhase::AwaitingKdeRest;
    const bool opening = m_pendingOpen || (moving ? state.u < -Layout::ZoomEpsilon : state.target == Layout::ZoomTarget::Overview);
    if (opening) {
        m_pendingOpen = false;
        m_model.zoomTo(Layout::ZoomTarget::Workspace, now);
        return;
    }
    open(now);
}

void ZoomController::evaluate(Anim::Duration now)
{
    const QList<Layout::WorkspaceStack> stacks = host().readEngine().workspaceStacks();
    m_model.evaluate(now, stacks);
    sendMagnifierTargets();
    updateShown();
    land(stacks);
    if (host().claim.held(ClaimOwner::Zoom) && !m_shown && !settling()) {
        host().scheduleFlush();
    }
}

void ZoomController::sendMagnifierTargets()
{
    for (const double target : m_model.takeMagnifierTargets()) {
        if (!m_bridge.zoomTo(target)) {
            applySettings();
            return;
        }
        m_kdeSent = true;
    }
}

void ZoomController::flushed()
{
    releaseClaimAtRest();
}

void ZoomController::claim()
{
    if (!host().claim.acquire(host().effect, ClaimOwner::Zoom)) {
        if (!std::exchange(m_reportedClaimTaken, true)) {
            qCWarning(lcKonveyor) << "konveyor: the overview is shown while another fullscreen effect holds the claim";
        }
        return;
    }
    m_reportedClaimTaken = false;
}

void ZoomController::releaseClaimAtRest()
{
    if (host().claim.held(ClaimOwner::Zoom) && !m_shown && !settling() && m_commands.empty()) {
        releaseClaim();
    }
}

void ZoomController::releaseClaim()
{
    host().claim.release(host().effect, ClaimOwner::Zoom);
}

void ZoomController::hardReset()
{
    m_commands.clear();
    m_direct = false;
    m_pendingOpen = false;
    m_kdeSent = false;
    m_filter.reset();
    m_model.reset();
    releaseClaim();
    m_shown = false;
    m_landWindow.reset();
}

void ZoomController::outputRemoved(const QString &name)
{
    if (name == m_focusOutput && (m_model.isActive() || !m_commands.empty())) {
        hardReset();
    }
}

void ZoomController::screenLocked(bool locked)
{
    if (locked) {
        hardReset();
    }
}

void ZoomController::teardown(bool compositorQuitting)
{
    host().gestures.setZoomSink(nullptr);
    m_enabled = false;
    if (compositorQuitting) {
        m_redirect->abandon();
        m_model.reset();
        return;
    }
    hardReset();
    m_redirect->setEnabled(false);
}

}
