#include "layout/overview/canvas.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace Konveyor::Layout
{

namespace
{

constexpr double FloorOfFit = 0.5;

void requireTiles(const WorkspaceStack &stack)
{
    if (!(stack.tileArea.height() > 0) || !(stack.tileArea.width() > 0)) {
        throw std::invalid_argument("the workspace stack of " + stack.output.toStdString() + " has an empty tile area");
    }
}

int activeRow(const WorkspaceStack &stack)
{
    return std::max(0, stack.activeIndex - 1);
}

int rowCount(const WorkspaceStack &stack)
{
    return std::max<int>(1, static_cast<int>(stack.workspaces.size()));
}

QPointF workAreaOffset(const WorkspaceStack &stack, const CanvasView &view)
{
    return stack.workArea.center() - stack.geometry.topLeft() - view.centre;
}

double rubberOffset(double over, double extent, double rubber, double zoom)
{
    return rubber > 0 ? rubber * extent * std::log(1.0 + 4.0 * over * zoom / extent) / zoom : 0.0;
}

std::pair<double, double> viewCentreRange(double low, double high, double extent)
{
    const double first = low + extent / 2.0;
    const double second = high - extent / 2.0;
    return {std::min(first, second), std::max(first, second)};
}

std::pair<double, double> reaching(std::pair<double, double> range, double from, bool reach)
{
    return reach ? std::pair {std::min(range.first, from), std::max(range.second, from)} : range;
}

double boundAxis(double value, double low, double high, double extent, double rubber, double zoom)
{
    if (value < low) {
        return low - rubberOffset(low - value, extent, rubber, zoom);
    }
    if (value > high) {
        return high + rubberOffset(value - high, extent, rubber, zoom);
    }
    return value;
}

QRectF rowSpan(const WorkspaceStack &stack, int row)
{
    QRectF span;
    if (row < 0 || row >= stack.workspaces.size()) {
        return span;
    }
    for (const StackWindow &window : stack.workspaces.at(row).windows) {
        span = span.isNull() ? window.frame : span.united(window.frame);
    }
    return span;
}

std::optional<double> windowCentreX(const WorkspaceStack &stack, int row, WindowId id)
{
    const QList<StackWindow> &windows = stack.workspaces.at(row).windows;
    const auto found = std::ranges::find(windows, id, &StackWindow::id);
    return found == windows.cend() ? std::nullopt : std::optional<double>(found->frame.center().x());
}

bool firstPlacement(QList<WindowId> &placedSticky, const StackWindow &window)
{
    if (!window.sticky) {
        return true;
    }
    if (placedSticky.contains(window.id)) {
        return false;
    }
    placedSticky.append(window.id);
    return true;
}

CanvasWindow placeWindow(const WorkspaceStack &stack, const CanvasView &view, int row, const StackWindow &window)
{
    CanvasWindow placed;
    placed.id = window.id;
    placed.row = row;
    placed.canvas = canvasRect(stack, row, window.frame);
    placed.screen = toScreen(stack, view, placed.canvas);
    placed.visible = placed.screen.intersects(stack.geometry);
    return placed;
}

double revealAxis(double low, double high, double regionLow, double regionHigh)
{
    if (high - low > regionHigh - regionLow) {
        return (regionLow + regionHigh) / 2.0 - (low + high) / 2.0;
    }
    if (low < regionLow) {
        return regionLow - low;
    }
    return high > regionHigh ? regionHigh - high : 0.0;
}

void markOffscreen(CanvasFrame &frame, const QRectF &workArea)
{
    constexpr double Tolerance = 0.5;
    bool left = false;
    bool right = false;
    bool top = false;
    bool bottom = false;
    for (const CanvasWindow &window : frame.windows) {
        left = left || window.screen.left() < workArea.left() - Tolerance;
        right = right || window.screen.right() > workArea.right() + Tolerance;
        top = top || window.screen.top() < workArea.top() - Tolerance;
        bottom = bottom || window.screen.bottom() > workArea.bottom() + Tolerance;
    }
    const std::pair<bool, EdgeSide> sides[]
        = {{left, EdgeSide::Left}, {right, EdgeSide::Right}, {top, EdgeSide::Top}, {bottom, EdgeSide::Bottom}};
    for (const auto &[present, side] : sides) {
        if (present) {
            frame.offscreen.append(side);
        }
    }
}

}

QHash<QString, WindowId> focusedWindows(const QList<WorkspaceState> &workspaces)
{
    QHash<QString, WindowId> focused;
    for (const WorkspaceState &workspace : workspaces) {
        if (workspace.isActive && workspace.activeWindow) {
            focused.insert(workspace.output, *workspace.activeWindow);
        }
    }
    return focused;
}

CanvasView canvasView(const WorkspaceStack &stack, const QPointF &camera, double zoom)
{
    return {QPointF(stack.geometry.width() / 2.0, stack.geometry.height() / 2.0), camera, zoom};
}

QPointF toScreen(const WorkspaceStack &stack, const CanvasView &view, QPointF canvas)
{
    return stack.geometry.topLeft() + view.centre + view.zoom * (canvas - view.camera);
}

QPointF toCanvas(const WorkspaceStack &stack, const CanvasView &view, QPointF screen)
{
    return view.camera + (screen - stack.geometry.topLeft() - view.centre) / view.zoom;
}

QRectF toScreen(const WorkspaceStack &stack, const CanvasView &view, const QRectF &canvas)
{
    return QRectF(toScreen(stack, view, canvas.topLeft()), canvas.size() * view.zoom);
}

double rowStride(const WorkspaceStack &stack)
{
    requireTiles(stack);
    return stack.tileArea.height() + stack.gap;
}

QRectF canvasRect(const WorkspaceStack &stack, int row, const QRectF &frame)
{
    return frame.translated(0, row * rowStride(stack));
}

QPointF alignedCamera(const WorkspaceStack &stack, double row)
{
    return QPointF(stack.geometry.width() / 2.0, stack.geometry.height() / 2.0 + row * rowStride(stack));
}

QRectF contentBounds(const WorkspaceStack &stack)
{
    const double stride = rowStride(stack);
    QRectF bounds;
    for (int row = 0; row < rowCount(stack); ++row) {
        const QRectF band = stack.tileArea.translated(0, row * stride);
        bounds = bounds.isNull() ? band : bounds.united(band);
    }
    for (int row = 0; row < stack.workspaces.size(); ++row) {
        for (const StackWindow &window : stack.workspaces.at(row).windows) {
            const int placed = window.sticky ? activeRow(stack) : row;
            bounds = bounds.united(window.frame.translated(0, placed * stride));
        }
    }
    return bounds.adjusted(-stack.gap, -stack.gap, stack.gap, stack.gap);
}

double fitZoom(const WorkspaceStack &stack)
{
    const QRectF bounds = contentBounds(stack);
    return std::min(stack.workArea.width() / bounds.width(), stack.workArea.height() / bounds.height());
}

ZoomLimits zoomLimits(const QList<WorkspaceStack> &stacks, const QString &focusOutput)
{
    const WorkspaceStack *focus = nullptr;
    double fit = std::numeric_limits<double>::max();
    for (const WorkspaceStack &stack : stacks) {
        fit = std::min(fit, fitZoom(stack));
        if (stack.output == focusOutput) {
            focus = &stack;
        }
    }
    if (!focus) {
        throw std::invalid_argument("no workspace stack for the focused output " + focusOutput.toStdString());
    }
    const double stride = rowStride(*focus);
    const double height = focus->workArea.height();
    const double two = height / (2 * stride + focus->gap);
    const double three = height / (3 * stride + focus->gap);
    const double focusFit = fitZoom(*focus);
    return {std::max(std::clamp(focusFit, three, two), focusFit), fit, fit * FloorOfFit};
}

QPointF restCamera(const WorkspaceStack &stack, double zoom, std::optional<WindowId> focused)
{
    const double stride = rowStride(stack);
    const int row = activeRow(stack);
    const QPointF offset = workAreaOffset(stack, canvasView(stack, {}, zoom)) / zoom;
    const QRectF span = rowSpan(stack, row);
    const bool wide = !span.isNull() && span.width() * zoom > stack.workArea.width();
    const std::optional<double> focusX = focused && wide ? windowCentreX(stack, row, *focused) : std::nullopt;
    double x = span.isNull() ? stack.tileArea.center().x() : span.center().x();
    if (focusX) {
        x = *focusX;
    }
    const QPointF centred(x - offset.x(), row * stride + stack.tileArea.center().y() - offset.y());
    return containCamera(stack, canvasView(stack, centred, zoom));
}

QPointF fitCamera(const WorkspaceStack &stack, double zoom)
{
    return contentBounds(stack).center() - workAreaOffset(stack, canvasView(stack, {}, zoom)) / zoom;
}

namespace
{

QPointF boundWithin(const WorkspaceStack &stack, const CanvasView &view, double rubber, QPointF from, bool reach)
{
    const QRectF bounds = contentBounds(stack);
    const QPointF offset = workAreaOffset(stack, view) / view.zoom;
    const auto [left, right]
        = reaching(viewCentreRange(bounds.left(), bounds.right(), stack.workArea.width() / view.zoom), from.x() + offset.x(), reach);
    const auto [top, bottom]
        = reaching(viewCentreRange(bounds.top(), bounds.bottom(), stack.workArea.height() / view.zoom), from.y() + offset.y(), reach);
    const double x = boundAxis(view.camera.x(), left - offset.x(), right - offset.x(), stack.workArea.width(), rubber, view.zoom);
    const double y = boundAxis(view.camera.y(), top - offset.y(), bottom - offset.y(), stack.workArea.height(), rubber, view.zoom);
    return QPointF(x, y);
}

}

QPointF boundCamera(const WorkspaceStack &stack, const CanvasView &view, double rubber)
{
    return boundWithin(stack, view, rubber, view.camera, false);
}

QPointF boundCameraFrom(const WorkspaceStack &stack, const CanvasView &view, double rubber, QPointF from)
{
    return boundWithin(stack, view, rubber, from, true);
}

QPointF containCamera(const WorkspaceStack &stack, const CanvasView &view)
{
    const QRectF bounds = contentBounds(stack);
    const QPointF bounded = boundCamera(stack, view, 0.0);
    const bool fitsWidth = bounds.width() * view.zoom <= stack.workArea.width();
    const bool fitsHeight = bounds.height() * view.zoom <= stack.workArea.height();
    return QPointF(fitsWidth ? bounded.x() : view.camera.x(), fitsHeight ? bounded.y() : view.camera.y());
}

CanvasFrame placeCanvas(const WorkspaceStack &stack, const CanvasView &view, double t, int stickyRow)
{
    CanvasFrame frame;
    frame.output = stack.output;
    frame.view = view;
    frame.t = t;
    QList<CanvasWindow> floating;
    QList<WindowId> placedSticky;
    for (int row = 0; row < stack.workspaces.size(); ++row) {
        for (const StackWindow &window : stack.workspaces.at(row).windows) {
            if (!firstPlacement(placedSticky, window)) {
                continue;
            }
            (window.floating ? floating : frame.windows).append(placeWindow(stack, view, window.sticky ? stickyRow : row, window));
        }
    }
    frame.windows.append(floating);
    if (stack.dragged) {
        frame.windows.append(placeWindow(stack, view, stack.dragged->row, stack.dragged->window));
    }
    markOffscreen(frame, stack.workArea);
    return frame;
}

QPointF revealCamera(const WorkspaceStack &stack, const CanvasView &view, const QRectF &canvas, double margin)
{
    const QRectF region = stack.workArea.adjusted(margin, margin, -margin, -margin);
    if (!(region.width() > 0) || !(region.height() > 0)) {
        throw std::invalid_argument("the reveal margin leaves no room in the work area of " + stack.output.toStdString());
    }
    const QRectF screen = toScreen(stack, view, canvas);
    const QPointF delta(revealAxis(screen.left(), screen.right(), region.left(), region.right()),
        revealAxis(screen.top(), screen.bottom(), region.top(), region.bottom()));
    return view.camera - delta / view.zoom;
}

}
