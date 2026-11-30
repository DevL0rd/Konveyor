#include "layout/overview/minimapgeometry.h"

#include <algorithm>
#include <stdexcept>

namespace Konveyor::Layout
{

namespace
{

constexpr double MorphArrival = 0.6;

struct Collected
{
    QRectF geometry;
    QRectF bounds;
    QList<MinimapWindow> windows;
    QList<MinimapRow> rows;
    QList<QLineF> separators;

    void shift(double dx)
    {
        bounds.translate(dx, 0);
        for (MinimapWindow &window : windows) {
            window.world.translate(dx, 0);
        }
        for (MinimapRow &row : rows) {
            row.world.translate(dx, 0);
        }
        for (QLineF &line : separators) {
            line.translate(dx, 0);
        }
    }
};

Collected collect(const WorkspaceStack &stack, Config::MinimapWorkspaces workspaces)
{
    const auto [first, last] = minimapRows(stack, workspaces);
    const double stride = rowStride(stack);
    const QPointF offset = stack.geometry.topLeft() - QPointF(0, first * stride);
    const int active = std::max(0, stack.activeIndex - 1);
    Collected collected;
    collected.geometry = stack.geometry;
    QRectF bounds;
    for (int row = first; row <= last; ++row) {
        const QRectF band = stack.tileArea.translated(0, row * stride);
        bounds = bounds.isNull() ? band : bounds.united(band);
    }
    const CanvasView view = canvasView(stack, QPointF(), 1.0);
    for (const CanvasWindow &window : placeCanvas(stack, view, 1.0, active).windows) {
        if (window.row < first || window.row > last) {
            continue;
        }
        bounds = bounds.united(window.canvas);
        collected.windows.append(MinimapWindow {window.id, stack.output, window.row, window.canvas.translated(offset), {}});
    }
    bounds = bounds.adjusted(-stack.gap, -stack.gap, stack.gap, stack.gap);
    collected.bounds = bounds.translated(offset);
    for (int row = first; row <= last; ++row) {
        const double top = row == first ? bounds.top() : separatorY(stack, row);
        const double bottom = row == last ? bounds.bottom() : separatorY(stack, row + 1);
        const QRectF band(QPointF(bounds.left(), top), QPointF(bounds.right(), bottom));
        const StackWorkspace &workspace = stack.workspaces.at(row);
        collected.rows.append(MinimapRow {stack.output, row, workspace.index, workspace.name, band.translated(offset), {}});
        if (row > first) {
            const double y = separatorY(stack, row);
            collected.separators.append(QLineF(QPointF(bounds.left(), y) + offset, QPointF(bounds.right(), y) + offset));
        }
    }
    return collected;
}

bool sharesRows(const QRectF &first, const QRectF &second)
{
    return first.top() < second.bottom() && second.top() < first.bottom();
}

QList<Collected> arranged(const QList<WorkspaceStack> &stacks, Config::MinimapWorkspaces workspaces)
{
    QList<Collected> placed;
    for (const WorkspaceStack &stack : stacks) {
        if (!stack.workspaces.isEmpty()) {
            placed.append(collect(stack, workspaces));
        }
    }
    std::ranges::sort(placed, {}, [](const Collected &collected) { return collected.geometry.left(); });
    for (int index = 1; index < placed.size(); ++index) {
        Collected &current = placed[index];
        double shift = 0;
        for (int before = 0; before < index; ++before) {
            const QRectF &other = placed.at(before).bounds;
            if (sharesRows(other, current.bounds)) {
                shift = std::max(shift, other.right() - current.bounds.left());
            }
        }
        current.shift(shift);
    }
    return placed;
}

}

std::pair<int, int> minimapRows(const WorkspaceStack &stack, Config::MinimapWorkspaces workspaces)
{
    const int last = std::max(0, static_cast<int>(stack.workspaces.size()) - 1);
    const int active = std::clamp(stack.activeIndex - 1, 0, last);
    switch (workspaces) {
    case Config::MinimapWorkspaces::Current:
        return {active, active};
    case Config::MinimapWorkspaces::Adjacent:
        return {std::max(0, active - 1), std::min(last, active + 1)};
    case Config::MinimapWorkspaces::All:
        return {0, last};
    }
    Q_UNREACHABLE();
}

QRectF MinimapLayout::toMini(const QRectF &world) const
{
    return QRectF(toMini(world.topLeft()), world.size() * scale);
}

QPointF MinimapLayout::toMini(const QPointF &world) const
{
    return rect.topLeft() + scale * (world - frame.topLeft());
}

MinimapLayout layoutMinimap(const QList<WorkspaceStack> &stacks, const QString &focusOutput, const MinimapLook &look)
{
    const auto host = std::ranges::find(stacks, focusOutput, &WorkspaceStack::output);
    if (host == stacks.cend()) {
        throw std::invalid_argument("no workspace stack for the minimap output " + focusOutput.toStdString());
    }
    MinimapLayout layout;
    layout.output = focusOutput;
    for (const Collected &collected : arranged(stacks, look.workspaces)) {
        layout.frame = layout.frame.isNull() ? collected.bounds : layout.frame.united(collected.bounds);
        layout.windows.append(collected.windows);
        layout.rows.append(collected.rows);
        layout.separators.append(collected.separators);
    }
    if (layout.frame.isEmpty()) {
        throw std::invalid_argument("the minimap of " + focusOutput.toStdString() + " has no workspace to show");
    }
    const double maxWidth = look.maxWidth * host->workArea.width();
    const double maxHeight = host->workArea.height() - 2 * look.margin;
    layout.scale = std::min({look.size, maxWidth / layout.frame.width(), maxHeight / layout.frame.height()});
    const QSizeF size = layout.frame.size() * layout.scale;
    layout.rect
        = QRectF(QPointF(host->workArea.right() - look.margin - size.width(), host->workArea.bottom() - look.margin - size.height()), size);
    for (MinimapWindow &window : layout.windows) {
        window.mini = layout.toMini(window.world);
    }
    for (MinimapRow &row : layout.rows) {
        row.mini = layout.toMini(row.world);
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
