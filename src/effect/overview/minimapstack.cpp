#include "overview/minimap.h"

#include "config/log.h"
#include "decorations/decorationlayer.h"
#include "kwin/windowregistry.h"
#include "layout/overview/hints.h"
#include "overview/zoomcontroller.h"

#include <effect/effecthandler.h>
#include <effect/effectwindow.h>
#include <window.h>

#include <algorithm>
#include <cmath>
#include <ranges>
#include <utility>

namespace Konveyor
{

namespace
{

constexpr double kHintGap = 8;
constexpr double kRowKeyGap = 6;
constexpr double kRowKeyScale = 0.85;
constexpr double kReachScale = 1.0;
constexpr double kReachInset = 6;

QRectF screensOf(const QList<Layout::WorkspaceStack> &stacks)
{
    QRectF screens;
    for (const Layout::WorkspaceStack &stack : stacks) {
        screens = screens.isNull() ? stack.geometry : screens.united(stack.geometry);
    }
    return screens;
}

}

Config::CornerRadius StackMinimap::radiusOf(Layout::WindowId id) const
{
    KWin::Window *window = host().windows.windowOf(id);
    if (!window) {
        return {};
    }
    const std::optional<Layout::WindowState> state = host().readEngine().windowState(id);
    return DecorationLayer::radiusFor(window, state ? state->cornerRadius : std::nullopt);
}

QList<StackMinimap::Copy> StackMinimap::copiesOf(const Layout::MinimapLayout &layout)
{
    QHash<Layout::WindowId, const Layout::MinimapWindow *> pending;
    for (const Layout::MinimapWindow &window : layout.windows) {
        pending.insert(window.id, &window);
    }
    const bool outlines = m_windows == Config::MinimapWindows::Outlines;
    const auto copyOf = [this, outlines](KWin::EffectWindow *window, const Layout::MinimapWindow &placed) {
        return Copy {window, placed.id, placed.mini, placed.mini, outlines ? radiusOf(placed.id) : Config::CornerRadius {}};
    };
    QList<Copy> copies;
    for (KWin::EffectWindow *window : KWin::effects->stackingOrder()) {
        const std::optional<Layout::WindowId> id = host().windows.idOf(window->window());
        const Layout::MinimapWindow *placed = id ? pending.take(*id) : nullptr;
        if (placed) {
            copies.append(copyOf(window, *placed));
        }
    }
    for (const Layout::MinimapWindow &placed : layout.windows) {
        if (!pending.contains(placed.id)) {
            continue;
        }
        if (!m_reportedMissing.contains(placed.id)) {
            m_reportedMissing.insert(placed.id);
            qCWarning(lcKonveyor) << "konveyor: the minimap has no KWin window for layout window" << placed.id
                                  << (outlines ? ", it draws its outline on top" : ", so its live copy is missing");
        }
        if (outlines) {
            copies.append(copyOf(nullptr, placed));
        }
    }
    return copies;
}

StackMinimap::Map StackMinimap::mapOf(
    const Layout::MinimapLayout &layout, const Layout::WorkspaceStack &home, const QList<Layout::WorkspaceStack> &stacks)
{
    Map map;
    map.layout = layout;
    map.workArea = home.workArea;
    map.screens = screensOf(stacks);
    for (const Layout::WorkspaceStack &stack : stacks) {
        map.activeRows.insert(stack.output, std::max(0, stack.activeIndex - 1));
    }
    map.copies = copiesOf(layout);
    const QHash<QString, Layout::WindowId> focused = Layout::focusedWindows(host().readEngine().workspaceStates());
    const auto focus = focused.constFind(layout.output);
    if (focus != focused.constEnd()) {
        map.focus = *focus;
        map.radius = radiusOf(*focus);
    }
    map.keys = rowKeysOf(layout);
    map.reach = reachKeysOf(layout, home.geometry);
    map.bounds = layout.rect.united(hintRect(layout.rect));
    for (const RowKey &key : std::as_const(map.keys)) {
        map.bounds = map.bounds.united(key.rect);
    }
    for (const RowKey &key : std::as_const(map.reach)) {
        map.bounds = map.bounds.united(key.rect);
    }
    return map;
}

QList<StackMinimap::RowKey> StackMinimap::rowKeysOf(const Layout::MinimapLayout &layout) const
{
    QList<RowKey> keys;
    if (layout.rows.size() < 2) {
        return keys;
    }
    for (const Layout::MinimapRow &row : layout.rows) {
        const std::optional<QString> shortcut = Layout::workspaceShortcut(host().config().binds, row.row, row.name);
        if (!shortcut) {
            continue;
        }
        const LabelLook look {{}, *shortcut, QColor(255, 255, 255, 240), kRowKeyScale};
        const QSizeF size = OverlayArt::labelSize(look);
        const QPointF at(layout.rect.left() - kRowKeyGap - size.width(), row.mini.center().y() - size.height() / 2);
        keys.append(RowKey {QRectF(at, size), look});
    }
    return keys;
}

QList<StackMinimap::RowKey> StackMinimap::reachKeysOf(const Layout::MinimapLayout &layout, const QRectF &screen) const
{
    QList<RowKey> keys;
    const std::optional<Layout::FocusReach> reach = host().readEngine().focusReach(layout.output);
    if (!reach) {
        return keys;
    }
    const QHash<Layout::WindowId, QString> hints = Layout::reachHints(host().config().binds, *reach);
    for (const Layout::MinimapWindow &window : layout.windows) {
        const auto hint = hints.constFind(window.id);
        if (hint == hints.constEnd() || window.output != layout.output || !window.mini.intersects(layout.rect)) {
            continue;
        }
        const LabelLook look {{}, *hint, QColor(255, 255, 255, 240), kReachScale};
        const QSizeF size = OverlayArt::labelSize(look);
        const QRectF inside = window.mini.intersected(layout.rect).adjusted(kReachInset, kReachInset, -kReachInset, -kReachInset);
        const bool fits = inside.width() >= size.width() && inside.height() >= size.height();
        const QPointF centre = fits ? inside.center() : QPointF(inside.center().x(), window.mini.intersected(layout.rect).bottom());
        QRectF rect(centre - QPointF(size.width() / 2, size.height() / 2), size);
        rect.moveLeft(std::clamp(rect.left(), screen.left(), screen.right() - size.width()));
        rect.moveTop(std::clamp(rect.top(), screen.top(), screen.bottom() - size.height()));
        rect.moveTopLeft(QPointF(std::round(rect.left()), std::round(rect.top())));
        keys.append(RowKey {rect, look});
    }
    return keys;
}

std::optional<StackMinimap::Map> StackMinimap::heldMap(const QList<Layout::WorkspaceStack> &stacks)
{
    const std::optional<Layout::WorkspaceStack> home = hostStack(stacks);
    if (!home) {
        if (!std::exchange(m_reportedNoFocus, true)) {
            qCWarning(lcKonveyor) << "konveyor: the minimap has no focused output with workspaces, so it is not shown";
        }
        return std::nullopt;
    }
    m_reportedNoFocus = false;
    if (outputBlocked(*home)) {
        return std::nullopt;
    }
    Map map = mapOf(Layout::layoutMinimap(stacks, home->output, m_look), *home, stacks);
    map.look = cardLook(*home, 0.0);
    return map;
}

QHash<Layout::WindowId, QRectF> StackMinimap::overviewRects(const QList<Layout::WorkspaceStack> &stacks, double &t) const
{
    QHash<Layout::WindowId, QRectF> rects;
    for (const Layout::WorkspaceStack &stack : stacks) {
        const std::optional<Layout::ZoomFrame> frame = m_zoom.model().frame(stack.output);
        if (!frame) {
            continue;
        }
        t = std::max(t, frame->t);
        const Layout::CanvasView view = Layout::canvasView(stack, frame->camera, frame->z);
        for (const Layout::CanvasWindow &window : Layout::placeCanvas(stack, view, frame->t, std::max(0, stack.activeIndex - 1)).windows) {
            rects.insert(window.id, window.screen);
        }
    }
    return rects;
}

StackMinimap::CardLook StackMinimap::cardLook(const Layout::WorkspaceStack &stack, double t) const
{
    const Config::OverviewBackdropLook &backdrop = host().config().overviewEffects.backdrop;
    const double shown = t + (1.0 - t) * (1.0 - Layout::morphProgress(t));
    const std::optional<Layout::ZoomLimits> limits = m_zoom.model().limits();
    if (!limits) {
        return {shown, {}, {}};
    }
    CardLook look {shown, Layout::lookRamps(shown, m_zoom.model().state().u, *limits), {}};
    if (backdrop.enabled) {
        const std::optional<Layout::ZoomFrame> frame = m_zoom.model().frame(stack.output);
        const QPointF pan = frame ? Layout::wallpaperPan(stack, Layout::canvasView(stack, frame->camera, frame->z)) : QPointF();
        look.wallpaper = Layout::parallaxShift(pan, stack.geometry.size(), backdrop.parallax, look.ramps.backdrop);
    }
    return look;
}

std::optional<StackMinimap::Map> StackMinimap::expandMap(const QList<Layout::WorkspaceStack> &stacks)
{
    const auto home = std::ranges::find(stacks, m_expand->output, &Layout::WorkspaceStack::output);
    if (home == stacks.cend()) {
        qCWarning(lcKonveyor) << "konveyor: the minimap expands on" << m_expand->output << "which has no workspace stack now, so it stops";
        m_expand.reset();
        return std::nullopt;
    }
    double t = 0;
    const QHash<Layout::WindowId, QRectF> targets = overviewRects(stacks, t);
    Map map = mapOf(*m_expand, *home, stacks);
    map.expanding = true;
    map.t = t;
    map.look = cardLook(*home, t);
    QList<Copy> copies;
    for (Copy copy : std::as_const(map.copies)) {
        const auto target = targets.constFind(copy.id);
        if (target != targets.constEnd()) {
            copy.to = *target;
            copies.append(copy);
        } else if (t <= Layout::ZoomEpsilon) {
            copies.append(copy);
        }
    }
    map.copies = std::move(copies);
    map.bounds = map.bounds.united(map.screens);
    return map;
}

bool StackMinimap::expandOver() const
{
    const Layout::ZoomState state = m_zoom.model().state();
    if (state.target == Layout::ZoomTarget::Overview) {
        return state.phase == Layout::ZoomPhase::Rest;
    }
    return state.u < -Layout::ZoomEpsilon || !m_zoom.isActive();
}

bool StackMinimap::covers(const QPointF &position) const
{
    return m_map && !m_map->expanding && m_map->layout.rect.contains(position);
}

void StackMinimap::clicked(const QPointF &position)
{
    if (!covers(position)) {
        return;
    }
    const Map &map = *m_map;
    const auto topFirst = map.copies | std::views::reverse;
    const auto hit = std::ranges::find_if(topFirst, [&position](const Copy &copy) { return copy.from.contains(position); });
    std::optional<Layout::WindowId> window;
    QString output = map.layout.output;
    if (hit != topFirst.end()) {
        window = hit->id;
        const auto placed = std::ranges::find(map.layout.windows, hit->id, &Layout::MinimapWindow::id);
        output = placed->output;
    }
    const Layout::ReturnWorkspace stay {output, map.activeRows.value(output)};
    m_expand = map.layout;
    host().minimapClicked();
    if (window) {
        m_zoom.openOverviewOn(stay, window);
    } else {
        m_zoom.requestOverview(Layout::OverviewRequest::Open);
    }
    KWin::effects->addRepaintFull();
}

QRectF StackMinimap::hintRect(const QRectF &rect) const
{
    if (!m_showHint) {
        return {};
    }
    const QSizeF size = m_hint.size();
    return QRectF(QPointF(rect.right() - size.width(), rect.top() - kHintGap - size.height()), size);
}

}
