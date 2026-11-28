#include "layout/overview/stackgeometry.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Konveyor::Layout
{

StackMetrics stackMetrics(const WorkspaceStack &stack, double t, const OverviewLook &look)
{
    StackMetrics metrics;
    metrics.view = stack.geometry.size();
    metrics.centre = QPointF(metrics.view.width() / 2.0, metrics.view.height() / 2.0);
    metrics.hg = stack.heightWithGap;
    metrics.stride = stack.heightWithGap + t * look.cardGap;
    metrics.rows = static_cast<int>(stack.workspaces.size());
    return metrics;
}

double alignedRow(const WorkspaceStack &stack)
{
    const int active = stack.activeIndex - 1;
    if (active < 0 || active >= static_cast<int>(stack.workspaces.size()) || stack.heightWithGap <= 0) {
        return std::max(0, active);
    }
    const double offset = stack.workspaces.at(active).realOrigin.y() - stack.geometry.top();
    return active - offset / stack.heightWithGap;
}

QPointF alignedCamera(const WorkspaceStack &stack)
{
    const StackMetrics metrics = stackMetrics(stack, 0, {});
    return metrics.centre + QPointF(0, alignedRow(stack) * metrics.hg);
}

QPointF alignedCameraAt(const WorkspaceStack &stack, int row)
{
    const StackMetrics metrics = stackMetrics(stack, 0, {});
    return metrics.centre + QPointF(0, row * metrics.hg);
}

QPointF clampCamera(const WorkspaceStack &stack, const OverviewLook &look, QPointF camera)
{
    const StackMetrics metrics = stackMetrics(stack, 1, look);
    const double last = std::max(0, metrics.rows - 1) * metrics.stride;
    camera.setY(std::clamp(camera.y(), metrics.centre.y(), metrics.centre.y() + last));
    return camera;
}

QPointF restCamera(const WorkspaceStack &stack, const OverviewLook &look)
{
    const StackMetrics metrics = stackMetrics(stack, 1, look);
    return clampCamera(stack, look, metrics.centre + QPointF(0, std::max(0, stack.activeIndex - 1) * metrics.stride));
}

StackView viewFor(const WorkspaceStack &stack, const ZoomFrame &frame)
{
    const StackMetrics metrics = stackMetrics(stack, frame.t, {});
    return {stack.geometry.topLeft() + metrics.centre, frame.camera, frame.z};
}

std::optional<int> StackResult::cardAt(QPointF global) const
{
    for (const PlacedCard &card : cards) {
        if (card.rect.contains(global)) {
            return card.row;
        }
    }
    return std::nullopt;
}

int StackResult::nearestRow(QPointF global) const
{
    int best = 0;
    double distance = std::numeric_limits<double>::max();
    for (const PlacedCard &card : cards) {
        const double d = std::abs(card.rect.center().y() - global.y());
        if (d < distance) {
            distance = d;
            best = card.row;
        }
    }
    return best;
}

StackResult computeStack(const WorkspaceStack &stack, const StackView &view, double t, const OverviewLook &look, const WindowFrames &frames)
{
    const StackMetrics metrics = stackMetrics(stack, t, look);
    StackResult result;
    result.output = stack.output;
    result.view = view;
    for (int row = 0; row < stack.workspaces.size(); ++row) {
        const StackWorkspace &workspace = stack.workspaces.at(row);
        PlacedCard card;
        card.workspace = workspace.id;
        card.row = row;
        card.rect = view.toGlobal(QRectF(QPointF(0, row * metrics.stride), metrics.view));
        card.radius = t * look.cardRadius;
        card.dim = t * look.backdropDim;
        card.outline = t;
        card.isActive = workspace.isActive;
        card.isEmpty = workspace.isEmpty;
        card.visible = card.rect.intersects(stack.geometry);
        result.cards.append(card);
        for (const WindowId id : workspace.windows) {
            const auto frame = frames.constFind(id);
            if (frame == frames.constEnd()) {
                result.unframed.append(id);
                continue;
            }
            PlacedWindow placed;
            placed.id = id;
            placed.workspace = workspace.id;
            placed.row = row;
            placed.live = *frame;
            const QRectF relative = frame->translated(-workspace.realOrigin);
            placed.painted = view.toGlobal(relative.translated(0, row * metrics.stride));
            placed.scale = view.zoom;
            placed.offset = placed.painted.topLeft() - frame->topLeft();
            placed.clip = card.rect;
            placed.visible = placed.painted.intersects(card.rect) && placed.painted.intersects(stack.geometry);
            result.windows.append(placed);
        }
    }
    return result;
}

std::vector<int> reorderShifts(int count, int from, int to)
{
    std::vector<int> shifts(static_cast<std::size_t>(std::max(count, 0)), 0);
    for (int row = 0; row < count; ++row) {
        if (to > from && row > from && row <= to) {
            shifts[static_cast<std::size_t>(row)] = -1;
        } else if (to < from && row >= to && row < from) {
            shifts[static_cast<std::size_t>(row)] = 1;
        }
    }
    return shifts;
}

}
