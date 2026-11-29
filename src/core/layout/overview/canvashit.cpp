#include "layout/overview/canvas.h"

#include <algorithm>
#include <cmath>
#include <ranges>

namespace Konveyor::Layout
{

namespace
{

const CanvasWindow *find(const CanvasFrame &frame, WindowId id)
{
    const auto found = std::ranges::find(frame.windows, id, &CanvasWindow::id);
    return found == frame.windows.cend() ? nullptr : &*found;
}

double distance(const QRectF &a, const QRectF &b)
{
    const QPointF delta = a.center() - b.center();
    return std::hypot(delta.x(), delta.y());
}

double overlap(const QRectF &a, const QRectF &b)
{
    return std::max(0.0, std::min(a.right(), b.right()) - std::max(a.left(), b.left()));
}

std::optional<WindowId> sideways(const CanvasFrame &frame, const CanvasWindow &from, bool right)
{
    const CanvasWindow *best = nullptr;
    for (const CanvasWindow &window : frame.windows) {
        const double side = window.canvas.center().x() - from.canvas.center().x();
        if (window.id == from.id || window.row != from.row || (right ? !(side > 0) : !(side < 0))) {
            continue;
        }
        if (!best || distance(window.canvas, from.canvas) < distance(best->canvas, from.canvas)) {
            best = &window;
        }
    }
    return best ? std::optional<WindowId>(best->id) : std::nullopt;
}

std::optional<int> nextRow(const CanvasFrame &frame, int from, int step)
{
    std::optional<int> nearest;
    for (const CanvasWindow &window : frame.windows) {
        const int offset = (window.row - from) * step;
        if (offset > 0 && (!nearest || offset < *nearest)) {
            nearest = offset;
        }
    }
    return nearest ? std::optional<int>(from + *nearest * step) : std::nullopt;
}

bool closerVertically(const CanvasWindow &candidate, const CanvasWindow &best, const CanvasWindow &from)
{
    const double shared = overlap(candidate.canvas, from.canvas);
    const double bestShared = overlap(best.canvas, from.canvas);
    return shared > bestShared || (shared == bestShared && distance(candidate.canvas, from.canvas) < distance(best.canvas, from.canvas));
}

std::optional<WindowId> vertical(const CanvasFrame &frame, const CanvasWindow &from, int step)
{
    const std::optional<int> row = nextRow(frame, from.row, step);
    if (!row) {
        return std::nullopt;
    }
    const CanvasWindow *best = nullptr;
    for (const CanvasWindow &window : frame.windows) {
        if (window.row == *row && (!best || closerVertically(window, *best, from))) {
            best = &window;
        }
    }
    return best->id;
}

}

std::optional<WindowId> windowAt(const CanvasFrame &frame, QPointF global)
{
    for (const CanvasWindow &window : std::views::reverse(frame.windows)) {
        if (window.visible && window.screen.contains(global)) {
            return window.id;
        }
    }
    return std::nullopt;
}

int rowAt(const WorkspaceStack &stack, const CanvasView &view, QPointF global)
{
    const double y = toCanvas(stack, view, global).y() - stack.tileArea.top();
    const int row = static_cast<int>(std::floor((y + stack.gap / 2.0) / rowStride(stack)));
    return std::clamp(row, 0, std::max<int>(0, static_cast<int>(stack.workspaces.size()) - 1));
}

double separatorY(const WorkspaceStack &stack, int row)
{
    return row * rowStride(stack) + stack.tileArea.top() - stack.gap / 2.0;
}

int gapAt(const WorkspaceStack &stack, const CanvasView &view, QPointF global)
{
    const double y = toCanvas(stack, view, global).y() - stack.tileArea.top() + stack.gap / 2.0;
    const int gap = static_cast<int>(std::lround(y / rowStride(stack)));
    return std::clamp(gap, 0, static_cast<int>(stack.workspaces.size()));
}

int reorderedRow(int row, int gap)
{
    return gap <= row ? gap : gap - 1;
}

std::optional<WindowId> neighbour(const CanvasFrame &frame, WindowId from, Direction direction)
{
    const CanvasWindow *origin = find(frame, from);
    if (!origin) {
        return std::nullopt;
    }
    switch (direction) {
    case Direction::Left:
        return sideways(frame, *origin, false);
    case Direction::Right:
        return sideways(frame, *origin, true);
    case Direction::Up:
        return vertical(frame, *origin, -1);
    case Direction::Down:
        return vertical(frame, *origin, 1);
    }
    return std::nullopt;
}

}
