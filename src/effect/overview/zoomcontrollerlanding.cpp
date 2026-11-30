#include "overview/zoomcontroller.h"

#include "config/log.h"

#include <algorithm>

namespace Konveyor
{

void ZoomController::updateShown()
{
    const bool shown = m_model.state().u < -Layout::ZoomEpsilon;
    if (shown == std::exchange(m_shown, shown)) {
        return;
    }
    if (shown) {
        claim();
        return;
    }
    host().changeEngine().releaseCanvasViews();
    host().scheduleFlush();
}

void ZoomController::land(const QList<Layout::WorkspaceStack> &stacks)
{
    if (const std::optional<Layout::ReturnWorkspace> target = m_model.takeLanding()) {
        landOn(*target, stacks);
    }
    if (m_landWindow && !m_shown && !settling()) {
        activatePendingWindow();
    }
}

void ZoomController::landOn(const Layout::ReturnWorkspace &target, const QList<Layout::WorkspaceStack> &stacks)
{
    const auto stack = std::ranges::find(stacks, target.output, &Layout::WorkspaceStack::output);
    if (stack == stacks.cend() || target.row < 0 || target.row >= stack->workspaces.size()) {
        qCCritical(lcKonveyor) << "konveyor: the zoom landed on workspace row" << target.row << "of" << target.output
                               << "which does not exist";
        return;
    }
    const int index = stack->workspaces.at(target.row).index;
    if (index == stack->activeIndex) {
        return;
    }
    host().changeEngine().focusWorkspace(target.output, index);
    host().scheduleFlush();
}

void ZoomController::activatePendingWindow()
{
    const Layout::WindowId id = *std::exchange(m_landWindow, std::nullopt);
    if (!host().readEngine().hasWindow(id)) {
        qCInfo(lcKonveyor) << "konveyor: window" << id << "closed before the overview landed on it";
        return;
    }
    host().changeEngine().focusWindow(id);
    host().scheduleFlush();
}

}
