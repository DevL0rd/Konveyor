#include "overview/transitions.h"

#include "config/log.h"
#include "kwin/windowregistry.h"
#include "overview/canvasrenderer.h"
#include "overview/visibilityholds.h"

#include <effect/effecthandler.h>
#include <window.h>

#include <QHash>

#include <utility>

namespace Konveyor
{

WorkspaceTransitions::WorkspaceTransitions(OverviewHost &host, CanvasRenderer &renderer)
    : OverviewPart(host)
    , m_renderer(renderer)
{ }

WorkspaceTransitions::~WorkspaceTransitions() = default;

void WorkspaceTransitions::desktopSwitching()
{
    if (host().readEngine().isWorkspaceTransitioning()) {
        claim();
    }
}

void WorkspaceTransitions::flushed()
{
    if (host().readEngine().isWorkspaceTransitioning()) {
        holdLeavingWindows();
        return;
    }
    releaseHolds();
    releaseClaim();
}

void WorkspaceTransitions::teardown(bool compositorQuitting)
{
    releaseHolds();
    if (compositorQuitting) {
        host().claim.forget(ClaimOwner::Transition);
    } else {
        host().claim.release(host().effect, ClaimOwner::Transition);
    }
}

QSet<KWin::EffectWindow *> WorkspaceTransitions::windowsToHold() const
{
    const Layout::Engine &engine = host().readEngine();
    QHash<QString, QRectF> outputs;
    for (const Layout::WorkspaceStack &stack : engine.workspaceStacks()) {
        outputs.insert(stack.output, stack.geometry);
    }
    QSet<KWin::EffectWindow *> windows;
    for (const Layout::WindowState &state : engine.windowStates()) {
        if (state.onActiveWorkspace || !state.visible || !state.renderFrame.intersects(outputs.value(state.output))) {
            continue;
        }
        KWin::Window *window = host().windows.windowOf(state.id);
        if (window && window->effectWindow()) {
            windows.insert(window->effectWindow());
        }
    }
    return windows;
}

void WorkspaceTransitions::holdLeavingWindows()
{
    VisibilityHolds *holds = m_renderer.holds();
    if (!holds) {
        if (!std::exchange(m_reportedMissingHolds, true)) {
            qCCritical(lcKonveyor) << "konveyor: a workspace transition cannot keep the other workspace painted: the renderer provides no "
                                      "visibility holds";
        }
        return;
    }
    holds->set(HoldOwner::Transition, windowsToHold());
    m_holding = true;
}

void WorkspaceTransitions::releaseHolds()
{
    if (!m_holding) {
        return;
    }
    m_holding = false;
    if (VisibilityHolds *holds = m_renderer.holds()) {
        holds->release(HoldOwner::Transition);
    }
}

void WorkspaceTransitions::claim()
{
    host().claim.acquire(host().effect, ClaimOwner::Transition);
}

void WorkspaceTransitions::releaseClaim()
{
    host().claim.release(host().effect, ClaimOwner::Transition);
}

}
