#include "layout/overview/minimapgeometry.h"

#include <algorithm>

namespace Konveyor::Layout
{

MinimapLayout layoutMinimap(const WorkspaceStack &stack, const OverviewLook &look, const MinimapLook &minimap)
{
    const StackMetrics metrics = stackMetrics(stack, 1, look);
    const double height = minimap.size * metrics.view.height();
    const double contentHeight = std::max(0.0, height - 2 * minimap.padding);
    const double span = (minimap.visibleCards - 1) * metrics.stride + metrics.view.height();
    const double zoom = contentHeight / span;
    const double width = zoom * metrics.view.width() + 2 * minimap.padding;
    MinimapLayout layout;
    layout.output = stack.output;
    layout.rect = QRectF(stack.workArea.right() - minimap.margin - width, stack.workArea.bottom() - minimap.margin - height, width, height);
    layout.content = layout.rect.adjusted(minimap.padding, minimap.padding, -minimap.padding, -minimap.padding);
    const QPointF camera = metrics.centre + QPointF(0, std::max(0, stack.activeIndex - 1) * metrics.stride);
    layout.view = {layout.content.center(), camera, zoom};
    return layout;
}

QRectF morphRect(const QRectF &from, const QRectF &to, double t)
{
    const double k = std::clamp(t, 0.0, 1.0);
    return QRectF(from.topLeft() + (to.topLeft() - from.topLeft()) * k, from.size() + (to.size() - from.size()) * k);
}

double morphOpacity(double t)
{
    return t <= 0.6 ? 1.0 : std::clamp(1.0 - (t - 0.6) / 0.4, 0.0, 1.0);
}

}
