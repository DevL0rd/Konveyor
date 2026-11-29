#include "overview/overviewhit.h"

#include "kwin/windowregistry.h"
#include "overview/textpill.h"

#include <effect/effecthandler.h>
#include <effect/effectwindow.h>
#include <window.h>

#include <QList>

#include <algorithm>
#include <cmath>

namespace Konveyor
{

namespace
{

constexpr double ChevronHitSize = 48;
constexpr double ChevronHitInset = 8;
constexpr double SeparatorGrab = 6;
constexpr double LabelInset = 24;

constexpr Layout::EdgeSide AllSides[] = {Layout::EdgeSide::Left, Layout::EdgeSide::Right, Layout::EdgeSide::Top, Layout::EdgeSide::Bottom};

}

OverviewHits::OverviewHits(OverviewHost &host, const Layout::ZoomModel &zoom)
    : m_host(host)
    , m_zoom(zoom)
{ }

bool OverviewHits::shown() const
{
    return m_zoom.state().u < -Layout::ZoomEpsilon;
}

QRectF OverviewHits::chevronRect(const Layout::WorkspaceStack &stack, Layout::EdgeSide side)
{
    const QRectF area = stack.workArea;
    const QPointF centre = area.center();
    const double half = ChevronHitSize / 2;
    switch (side) {
    case Layout::EdgeSide::Left:
        return QRectF(area.left() + ChevronHitInset, centre.y() - half, ChevronHitSize, ChevronHitSize);
    case Layout::EdgeSide::Right:
        return QRectF(area.right() - ChevronHitInset - ChevronHitSize, centre.y() - half, ChevronHitSize, ChevronHitSize);
    case Layout::EdgeSide::Top:
        return QRectF(centre.x() - half, area.top() + ChevronHitInset, ChevronHitSize, ChevronHitSize);
    case Layout::EdgeSide::Bottom:
        return QRectF(centre.x() - half, area.bottom() - ChevronHitInset - ChevronHitSize, ChevronHitSize, ChevronHitSize);
    }
    Q_UNREACHABLE();
}

QString OverviewHits::separatorText(const Layout::StackWorkspace &workspace)
{
    return workspace.name.isEmpty() ? QString::number(workspace.index) : workspace.name;
}

double OverviewHits::separatorScreenY(const Layout::WorkspaceStack &stack, const Layout::CanvasView &view, int row)
{
    return Layout::toScreen(stack, view, QPointF(0, Layout::separatorY(stack, row))).y();
}

QRectF OverviewHits::separatorLabelRect(const Layout::WorkspaceStack &stack, int row, double y)
{
    const QSizeF size = textPillSize(separatorText(stack.workspaces.at(row)));
    return QRectF(QPointF(stack.workArea.left() + LabelInset, y - size.height() / 2), size);
}

std::optional<CanvasPick> OverviewHits::build(const Layout::WorkspaceStack &stack) const
{
    const std::optional<Layout::ZoomFrame> frame = m_zoom.frame(stack.output);
    if (!frame || stack.workspaces.isEmpty()) {
        return std::nullopt;
    }
    CanvasPick pick;
    pick.stack = stack;
    pick.view = Layout::canvasView(stack, frame->camera, frame->z);
    pick.frame = Layout::placeCanvas(stack, pick.view, frame->t, stack.activeIndex - 1);
    for (const Layout::CanvasWindow &placed : pick.frame.windows) {
        KWin::Window *window = m_host.windows.windowOf(placed.id);
        if (window && window->effectWindow()) {
            pick.windows.insert(placed.id, window->effectWindow());
        }
    }
    return pick;
}

std::optional<CanvasPick> OverviewHits::pickAt(const QPointF &global) const
{
    for (const Layout::WorkspaceStack &stack : m_host.readEngine().workspaceStacks()) {
        if (stack.geometry.contains(global)) {
            return build(stack);
        }
    }
    return std::nullopt;
}

std::optional<CanvasPick> OverviewHits::pickOf(const QString &output) const
{
    for (const Layout::WorkspaceStack &stack : m_host.readEngine().workspaceStacks()) {
        if (stack.output == output) {
            return build(stack);
        }
    }
    return std::nullopt;
}

bool OverviewHits::carriesWindow(KWin::EffectWindow *window) const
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
    return !window->isDesktop() && !carriesWindow(window);
}

bool OverviewHits::isOverlayAt(const QPointF &global) const
{
    const QList<KWin::EffectWindow *> order = KWin::effects->stackingOrder();
    return std::ranges::any_of(order, [this, &global](KWin::EffectWindow *window) {
        return !window->isDeleted() && window->isVisible() && window->frameGeometry().contains(global) && isOverlay(window);
    });
}

std::optional<OverviewHit> OverviewHits::windowHit(const CanvasPick &pick, const QPointF &global) const
{
    const QList<KWin::EffectWindow *> order = KWin::effects->stackingOrder();
    std::optional<OverviewHit> best;
    qsizetype bestOrder = -2;
    for (const Layout::CanvasWindow &placed : pick.frame.windows) {
        if (!placed.visible || !placed.screen.contains(global)) {
            continue;
        }
        const qsizetype stacking = order.indexOf(pick.windows.value(placed.id, nullptr));
        if (stacking > bestOrder) {
            bestOrder = stacking;
            best = OverviewHit {HitKind::Window, pick.stack.output, placed.row, placed.id, std::nullopt};
        }
    }
    return best;
}

std::optional<OverviewHit> OverviewHits::chevronHit(const CanvasPick &pick, const QPointF &global) const
{
    for (const Layout::EdgeSide side : AllSides) {
        if (pick.frame.offscreen.contains(side) && chevronRect(pick.stack, side).contains(global)) {
            return OverviewHit {HitKind::Chevron, pick.stack.output, 0, 0, side};
        }
    }
    return std::nullopt;
}

std::optional<OverviewHit> OverviewHits::separatorHit(const CanvasPick &pick, const QPointF &global, bool labelsOnly) const
{
    if (!pick.stack.workArea.contains(global)) {
        return std::nullopt;
    }
    for (int row = 1; row < pick.stack.workspaces.size(); ++row) {
        const double y = separatorScreenY(pick.stack, pick.view, row);
        const bool onLabel = separatorLabelRect(pick.stack, row, y).contains(global);
        if (onLabel || (!labelsOnly && std::abs(global.y() - y) <= SeparatorGrab)) {
            return OverviewHit {HitKind::Separator, pick.stack.output, row, 0, std::nullopt};
        }
    }
    return std::nullopt;
}

std::optional<OverviewHit> OverviewHits::hit(const QPointF &global) const
{
    const std::optional<CanvasPick> pick = pickAt(global);
    if (!pick) {
        return std::nullopt;
    }
    if (isOverlayAt(global)) {
        return OverviewHit {HitKind::Overlay, pick->stack.output, 0, 0, std::nullopt};
    }
    if (const std::optional<OverviewHit> chevron = chevronHit(*pick, global)) {
        return chevron;
    }
    if (const std::optional<OverviewHit> label = separatorHit(*pick, global, true)) {
        return label;
    }
    if (const std::optional<OverviewHit> window = windowHit(*pick, global)) {
        return window;
    }
    if (const std::optional<OverviewHit> line = separatorHit(*pick, global, false)) {
        return line;
    }
    return OverviewHit {HitKind::Canvas, pick->stack.output, rowAt(*pick, global), 0, std::nullopt};
}

int OverviewHits::rowAt(const CanvasPick &pick, const QPointF &global) const
{
    return Layout::rowAt(pick.stack, pick.view, global);
}

QPointF OverviewHits::canvasPoint(const CanvasPick &pick, const QPointF &global) const
{
    return Layout::toCanvas(pick.stack, pick.view, global);
}

QPointF OverviewHits::engineLocal(const CanvasPick &pick, const QPointF &global) const
{
    const int row = rowAt(pick, global);
    const QPointF local = canvasPoint(pick, global) - QPointF(0, row * Layout::rowStride(pick.stack));
    return pick.stack.geometry.topLeft() + local;
}

std::optional<Layout::CanvasWindow> OverviewHits::placed(const CanvasPick &pick, Layout::WindowId id) const
{
    const auto found = std::ranges::find(pick.frame.windows, id, &Layout::CanvasWindow::id);
    if (found == pick.frame.windows.cend()) {
        return std::nullopt;
    }
    return *found;
}

}
