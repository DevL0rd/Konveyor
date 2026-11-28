#include "overview/minimap.h"

#include "config/log.h"
#include "kwin/windowregistry.h"
#include "overview/zoomcontroller.h"

#include <effect/effecthandler.h>
#include <effect/effectwindow.h>
#include <window.h>

#include <algorithm>
#include <ranges>
#include <utility>

namespace Konveyor
{

namespace
{

Layout::WindowFrames framesOf(const WindowRegistry &registry, const Layout::WorkspaceStack &stack)
{
    Layout::WindowFrames frames;
    for (const Layout::StackWorkspace &workspace : stack.workspaces) {
        for (const Layout::WindowId id : workspace.windows) {
            KWin::Window *window = registry.windowOf(id);
            if (window && window->effectWindow()) {
                frames.insert(id, window->effectWindow()->frameGeometry());
            }
        }
    }
    return frames;
}

QRectF onActiveCard(
    const Layout::WorkspaceStack &stack, const Layout::StackResult &result, const QRectF &live, double t, const Layout::OverviewLook &look)
{
    const int row = stack.activeIndex - 1;
    const double stride = Layout::stackMetrics(stack, t, look).stride;
    const QRectF relative = live.translated(-stack.workspaces.at(row).realOrigin);
    return result.view.toGlobal(relative.translated(0, row * stride));
}

}

bool StackMinimap::expandOver() const
{
    const Layout::ZoomState state = m_zoom.model().state();
    if (state.target == Layout::ZoomTarget::Overview) {
        return state.phase == Layout::ZoomPhase::Rest;
    }
    return state.u < -Layout::ZoomEpsilon || !m_zoom.isActive();
}

QList<StackMinimap::Copy> StackMinimap::copiesOf(const Layout::WorkspaceStack &stack, const Layout::StackResult &result, double t) const
{
    QHash<KWin::EffectWindow *, const Layout::PlacedWindow *> placed;
    for (const Layout::PlacedWindow &window : result.windows) {
        KWin::Window *kwin = host().windows.windowOf(window.id);
        if (kwin && kwin->effectWindow()) {
            placed.insert(kwin->effectWindow(), &window);
        }
    }
    QList<Copy> copies;
    for (KWin::EffectWindow *window : KWin::effects->stackingOrder()) {
        const Layout::PlacedWindow *found = placed.value(window);
        if (!found) {
            continue;
        }
        const bool sticky = window->isOnAllDesktops();
        const QRectF rect = sticky ? onActiveCard(stack, result, found->live, t, m_look) : found->painted;
        copies.append({window, found->id, sticky ? stack.activeIndex - 1 : found->row, rect, rect});
    }
    return copies;
}

std::optional<StackMinimap::Map> StackMinimap::heldMap(const Layout::WorkspaceStack &stack)
{
    if (stack.workspaces.isEmpty() || outputBlocked(stack)) {
        return std::nullopt;
    }
    Map map;
    map.topmost = topmostOn(stack);
    if (!map.topmost) {
        return std::nullopt;
    }
    map.stack = stack;
    map.layout = Layout::layoutMinimap(stack, m_look, m_minimapLook);
    map.fromRadius = m_look.cardRadius * map.layout.view.zoom / m_overviewZoom;
    const Layout::StackResult mini = Layout::computeStack(stack, map.layout.view, 1.0, m_look, framesOf(host().windows, stack));
    for (const Layout::PlacedCard &card : mini.cards) {
        map.cards.append({card, card.rect, card.rect});
    }
    map.copies = copiesOf(stack, mini, 1.0);
    map.bounds = map.layout.rect.united(hintRect(map));
    return map;
}

std::optional<StackMinimap::Map> StackMinimap::expandMap(const Layout::WorkspaceStack &stack)
{
    const auto snapshot = m_expand.constFind(stack.output);
    if (snapshot == m_expand.constEnd() || stack.workspaces.isEmpty()) {
        return std::nullopt;
    }
    Map map;
    map.topmost = topmostOn(stack);
    if (!map.topmost) {
        return std::nullopt;
    }
    const std::optional<Layout::ZoomFrame> frame = m_zoom.model().frame(stack.output);
    map.stack = stack;
    map.layout = snapshot->layout;
    map.fromRadius = snapshot->radius;
    map.t = frame ? frame->t : 0.0;
    const Layout::StackView view = frame ? Layout::viewFor(stack, *frame) : map.layout.view;
    const Layout::StackResult main = Layout::computeStack(stack, view, frame ? frame->t : 1.0, m_look, framesOf(host().windows, stack));
    for (const Layout::PlacedCard &card : main.cards) {
        const auto from = snapshot->cards.constFind(card.workspace);
        if (from == snapshot->cards.constEnd()) {
            qCWarning(lcKonveyor) << "minimap expand has no starting card for workspace" << card.workspace << "on" << stack.output
                                  << ", that card is not morphed";
            continue;
        }
        map.cards.append({card, *from, card.rect});
    }
    for (Copy &copy : copiesOf(stack, main, map.t)) {
        const auto from = snapshot->windows.constFind(copy.id);
        if (from != snapshot->windows.constEnd()) {
            copy.from = *from;
            map.copies.append(copy);
        }
    }
    map.bounds = stack.geometry.united(map.layout.rect).united(hintRect(map));
    return map;
}

const StackMinimap::Map *StackMinimap::mapAt(const QPointF &position) const
{
    if (!m_expand.isEmpty()) {
        return nullptr;
    }
    for (const Map &map : std::as_const(m_maps)) {
        if (map.layout.rect.contains(position)) {
            return &map;
        }
    }
    return nullptr;
}

bool StackMinimap::covers(const QPointF &position) const
{
    return mapAt(position) != nullptr;
}

StackMinimap::Target StackMinimap::targetAt(const Map &map, const QPointF &position)
{
    if (!map.layout.content.contains(position)) {
        return {};
    }
    for (const Copy &copy : map.copies | std::views::reverse) {
        if (copy.from.intersected(cardRect(map, copy.row, 0.0)).contains(position)) {
            return {copy.row, copy.id};
        }
    }
    const auto card = std::ranges::find_if(map.cards, [&position](const CardMorph &each) { return each.from.contains(position); });
    return card == map.cards.cend() ? Target {} : Target {card->card.row, std::nullopt};
}

void StackMinimap::clicked(const QPointF &position)
{
    const Map *map = mapAt(position);
    if (!map) {
        return;
    }
    const QString output = map->stack.output;
    const Target target = targetAt(*map, position);
    QHash<QString, Snapshot> expand;
    for (const Map &each : std::as_const(m_maps)) {
        expand.insert(each.stack.output, snapshotOf(each));
    }
    m_expand = std::move(expand);
    host().minimapClicked();
    if (target.row) {
        m_zoom.openOverviewOn({output, *target.row}, target.window);
    } else {
        m_zoom.requestOverview(Layout::OverviewRequest::Open);
    }
    KWin::effects->addRepaintFull();
}

StackMinimap::Snapshot StackMinimap::snapshotOf(const Map &map) const
{
    Snapshot snapshot;
    snapshot.layout = map.layout;
    snapshot.radius = map.fromRadius;
    for (const CardMorph &card : map.cards) {
        snapshot.cards.insert(card.card.workspace, card.from);
    }
    for (const Copy &copy : map.copies) {
        snapshot.windows.insert(copy.id, copy.from);
    }
    return snapshot;
}

QRectF StackMinimap::cardRect(const Map &map, int row, double t)
{
    const auto card = std::ranges::find(map.cards, row, [](const CardMorph &each) { return each.card.row; });
    return card == map.cards.cend() ? QRectF() : Layout::morphRect(card->from, card->to, t);
}

QRectF StackMinimap::hintRect(const Map &map) const
{
    if (!m_showHint) {
        return {};
    }
    const QSizeF size = m_hint.size();
    const QRectF &rect = map.layout.rect;
    return QRectF(QPointF(rect.right() - size.width(), rect.top() - m_minimapLook.padding - size.height()), size);
}

}
