#include "layout/overview/minimapgeometry.h"

#include <algorithm>
#include <stdexcept>

namespace Konveyor::Layout
{

namespace
{

constexpr double MorphArrival = 0.6;

void collect(MinimapLayout &layout, const WorkspaceStack &stack, double zoom)
{
    const CanvasView view = canvasView(stack, fitCamera(stack, zoom), zoom);
    const int active = std::max(0, stack.activeIndex - 1);
    for (const CanvasWindow &window : placeCanvas(stack, view, 1.0, active).windows) {
        layout.windows.append(MinimapWindow {window.id, stack.output, window.row, window.screen, {}});
    }
    const QRectF bounds = contentBounds(stack);
    const QRectF canvas = toScreen(stack, view, bounds);
    layout.frame = layout.frame.isNull() ? canvas : layout.frame.united(canvas);
    for (int row = 1; row < stack.workspaces.size(); ++row) {
        const double y = separatorY(stack, row);
        layout.separators.append(
            QLineF(toScreen(stack, view, QPointF(bounds.left(), y)), toScreen(stack, view, QPointF(bounds.right(), y))));
    }
}

}

QRectF MinimapLayout::toMini(const QRectF &world) const
{
    return QRectF(toMini(world.topLeft()), world.size() * scale);
}

QPointF MinimapLayout::toMini(const QPointF &world) const
{
    return rect.topLeft() + scale * (world - frame.topLeft());
}

MinimapLayout layoutMinimap(
    const QList<WorkspaceStack> &stacks, const QString &focusOutput, const ZoomLimits &limits, const MinimapLook &look)
{
    const auto host = std::ranges::find(stacks, focusOutput, &WorkspaceStack::output);
    if (host == stacks.cend()) {
        throw std::invalid_argument("no workspace stack for the minimap output " + focusOutput.toStdString());
    }
    MinimapLayout layout;
    layout.output = focusOutput;
    for (const WorkspaceStack &stack : stacks) {
        collect(layout, stack, limits.floor);
    }
    const double maxHeight = look.size * host->workArea.height();
    const double maxWidth = host->workArea.width() - 2 * look.margin;
    layout.scale = std::min(maxHeight / layout.frame.height(), maxWidth / layout.frame.width());
    const QSizeF size = layout.frame.size() * layout.scale;
    layout.rect
        = QRectF(QPointF(host->workArea.right() - look.margin - size.width(), host->workArea.bottom() - look.margin - size.height()), size);
    for (MinimapWindow &window : layout.windows) {
        window.mini = layout.toMini(window.world);
    }
    for (QLineF &line : layout.separators) {
        line = QLineF(layout.toMini(line.p1()), layout.toMini(line.p2()));
    }
    return layout;
}

QRectF morphRect(const QRectF &from, const QRectF &to, double t)
{
    const double k = std::clamp(t, 0.0, 1.0);
    return QRectF(from.topLeft() + (to.topLeft() - from.topLeft()) * k, from.size() + (to.size() - from.size()) * k);
}

double morphProgress(double t)
{
    return std::clamp(t / MorphArrival, 0.0, 1.0);
}

double morphOpacity(double t)
{
    return t <= MorphArrival ? 1.0 : std::clamp(1.0 - (t - MorphArrival) / (1.0 - MorphArrival), 0.0, 1.0);
}

}
