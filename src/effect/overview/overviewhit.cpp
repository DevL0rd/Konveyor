#include "overview/overviewhit.h"

#include "kwin/windowregistry.h"

#include <effect/effecthandler.h>
#include <effect/effectwindow.h>
#include <window.h>

#include <QList>

#include <algorithm>

namespace Konveyor
{

namespace
{

QRectF onActiveCard(const StackPick &pick, const QRectF &live, const Layout::OverviewLook &look)
{
    const int row = pick.stack.activeIndex - 1;
    const Layout::StackMetrics metrics = Layout::stackMetrics(pick.stack, pick.t, look);
    const QRectF relative = live.translated(-pick.stack.workspaces.at(row).realOrigin);
    return pick.result.view.toGlobal(relative.translated(0, row * metrics.stride));
}

}

OverviewHits::OverviewHits(OverviewHost &host, const Layout::ZoomModel &zoom)
    : m_host(host)
    , m_zoom(zoom)
    , m_look(Layout::zoomSettingsFrom(host.config()).look)
{ }

void OverviewHits::configChanged(const Config::Config &config)
{
    m_look = Layout::zoomSettingsFrom(config).look;
}

bool OverviewHits::shown() const
{
    return m_zoom.state().u < -Layout::ZoomEpsilon;
}

std::optional<StackPick> OverviewHits::build(const Layout::WorkspaceStack &stack) const
{
    const std::optional<Layout::ZoomFrame> frame = m_zoom.frame(stack.output);
    if (!frame || stack.workspaces.isEmpty()) {
        return std::nullopt;
    }
    StackPick pick;
    pick.stack = stack;
    pick.t = frame->t;
    Layout::WindowFrames frames;
    for (const Layout::StackWorkspace &workspace : stack.workspaces) {
        for (const Layout::WindowId id : workspace.windows) {
            KWin::Window *window = m_host.windows.windowOf(id);
            if (window && window->effectWindow()) {
                pick.windows.insert(id, window->effectWindow());
                frames.insert(id, window->effectWindow()->frameGeometry());
            }
        }
    }
    pick.result = Layout::computeStack(stack, Layout::viewFor(stack, *frame), frame->t, m_look, frames);
    return pick;
}

std::optional<StackPick> OverviewHits::pickAt(const QPointF &global) const
{
    for (const Layout::WorkspaceStack &stack : m_host.readEngine().workspaceStacks()) {
        if (stack.geometry.contains(global)) {
            return build(stack);
        }
    }
    return std::nullopt;
}

std::optional<StackPick> OverviewHits::pickOf(const QString &output) const
{
    for (const Layout::WorkspaceStack &stack : m_host.readEngine().workspaceStacks()) {
        if (stack.output == output) {
            return build(stack);
        }
    }
    return std::nullopt;
}

bool OverviewHits::carriesCard(KWin::EffectWindow *window) const
{
    if (m_host.windows.idOf(window->window())) {
        return true;
    }
    if (window->window()->layer() == KWin::NormalLayer && (window->isNormalWindow() || window->isDialog())) {
        return true;
    }
    for (KWin::EffectWindow *parent = window->transientFor(); parent; parent = parent->transientFor()) {
        if (m_host.windows.idOf(parent->window())) {
            return true;
        }
    }
    return false;
}

bool OverviewHits::isOverlay(KWin::EffectWindow *window) const
{
    return !window->isDesktop() && !carriesCard(window);
}

bool OverviewHits::isOverlayAt(const QPointF &global) const
{
    const QList<KWin::EffectWindow *> order = KWin::effects->stackingOrder();
    return std::ranges::any_of(order, [this, &global](KWin::EffectWindow *window) {
        return !window->isDeleted() && window->isVisible() && window->frameGeometry().contains(global) && isOverlay(window);
    });
}

std::optional<OverviewHit> OverviewHits::windowHit(const StackPick &pick, const QPointF &global) const
{
    const QList<KWin::EffectWindow *> order = KWin::effects->stackingOrder();
    std::optional<OverviewHit> best;
    qsizetype bestOrder = -1;
    for (const Layout::PlacedWindow &placed : pick.result.windows) {
        KWin::EffectWindow *window = pick.windows.value(placed.id, nullptr);
        if (!placed.visible || !window) {
            continue;
        }
        const bool sticky = window->isOnAllDesktops();
        const int row = sticky ? pick.stack.activeIndex - 1 : placed.row;
        const QRectF frame = sticky ? onActiveCard(pick, placed.live, m_look) : placed.painted;
        const QRectF clip = pick.result.cards.at(row).rect.intersected(pick.stack.geometry);
        const qsizetype stacking = order.indexOf(window);
        if (stacking > bestOrder && frame.intersected(clip).contains(global)) {
            bestOrder = stacking;
            best = OverviewHit {HitKind::Window, pick.stack.output, row, placed.id};
        }
    }
    return best;
}

std::optional<OverviewHit> OverviewHits::hit(const QPointF &global) const
{
    const std::optional<StackPick> pick = pickAt(global);
    if (!pick) {
        return std::nullopt;
    }
    if (isOverlayAt(global)) {
        return OverviewHit {HitKind::Overlay, pick->stack.output, 0, 0};
    }
    if (const std::optional<OverviewHit> window = windowHit(*pick, global)) {
        return window;
    }
    if (const std::optional<int> card = pick->result.cardAt(global)) {
        return OverviewHit {HitKind::Card, pick->stack.output, *card, 0};
    }
    return OverviewHit {HitKind::Backdrop, pick->stack.output, pick->result.nearestRow(global), 0};
}

int OverviewHits::rowAt(const StackPick &pick, const QPointF &global) const
{
    return pick.result.cardAt(global).value_or(pick.result.nearestRow(global));
}

QPointF OverviewHits::engineLocal(const StackPick &pick, const QPointF &global) const
{
    const int row = rowAt(pick, global);
    const Layout::StackMetrics metrics = Layout::stackMetrics(pick.stack, pick.t, m_look);
    const QPointF inCard = pick.result.view.toStack(global) - QPointF(0, row * metrics.stride);
    return pick.stack.workspaces.at(row).realOrigin + inCard;
}

double OverviewHits::rowsPerPixel(const StackPick &pick) const
{
    const Layout::StackMetrics metrics = Layout::stackMetrics(pick.stack, pick.t, m_look);
    return 1.0 / (metrics.stride * pick.result.view.zoom);
}

}
