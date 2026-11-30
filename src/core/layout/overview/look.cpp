#include "layout/overview/look.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace Konveyor::Layout
{

namespace
{

constexpr double RecedeSpan = 1.5;

double smoothstep(double low, double high, double x)
{
    const double s = std::clamp((x - low) / (high - low), 0.0, 1.0);
    return s * s * (3.0 - 2.0 * s);
}

int activeRowOf(const WorkspaceStack &stack)
{
    return std::max(0, stack.activeIndex - 1);
}

void requireSpread(double spread)
{
    if (std::isnan(spread) || spread < 0.0 || spread >= 1.0) {
        throw std::invalid_argument("the cascade spread must be at least 0 and below 1");
    }
}

}

LookRamps lookRamps(double t, double u, const ZoomLimits &limits)
{
    if (!(limits.overview > 0) || !(limits.floor > 0)) {
        throw std::invalid_argument("the look ramps need positive overview and floor zoom limits");
    }
    const double clamped = std::clamp(t, 0.0, 1.0);
    const double uOverview = std::log(limits.overview);
    const double uFloor = std::log(limits.floor);
    const double span = uFloor - uOverview;
    LookRamps ramps;
    ramps.backdrop = smoothstep(0.0, 0.6, clamped);
    ramps.windows = smoothstep(0.2, 1.0, clamped);
    ramps.labels = smoothstep(0.55, 1.0, clamped);
    ramps.ambient = smoothstep(0.4, 1.0, clamped);
    ramps.depth = clamped > 0.0 && std::abs(span) > 0.0 ? std::clamp((u - uOverview) / span, 0.0, 1.0) : 0.0;
    return ramps;
}

double viewRow(const WorkspaceStack &stack, const CanvasView &view)
{
    return (view.camera.y() - view.centre.y()) / rowStride(stack);
}

double rowRecede(double row, double viewRow, double reach)
{
    return smoothstep(reach, reach + RecedeSpan, std::abs(row - viewRow));
}

QPointF wallpaperPan(const WorkspaceStack &stack, const CanvasView &view)
{
    return (view.camera - alignedCamera(stack, activeRowOf(stack))) * view.zoom;
}

WallpaperShift parallaxShift(QPointF pan, QSizeF output, double amount, double ramp)
{
    WallpaperShift shift;
    shift.scale = 1.0 + amount * ramp;
    const double marginX = (shift.scale - 1.0) * output.width() / 2.0;
    const double marginY = (shift.scale - 1.0) * output.height() / 2.0;
    const auto soft = [](double raw, double margin) { return margin > 0.0 ? margin * std::tanh(raw / margin) : 0.0; };
    shift.offset = QPointF(soft(-amount * ramp * pan.x(), marginX), soft(-amount * ramp * pan.y(), marginY));
    return shift;
}

QRectF liftedRect(const QRectF &screen, double lift)
{
    const QSizeF size = screen.size() * (1.0 + lift);
    return QRectF(screen.center() - QPointF(size.width() / 2.0, size.height() / 2.0), size);
}

QMarginsF overflow(const WorkspaceStack &stack, const CanvasView &view)
{
    const QRectF content = toScreen(stack, view, contentBounds(stack));
    const QRectF area = stack.workArea;
    return QMarginsF(std::max(0.0, area.left() - content.left()), std::max(0.0, area.top() - content.top()),
        std::max(0.0, content.right() - area.right()), std::max(0.0, content.bottom() - area.bottom()));
}

double cascadeDelay(QPointF centre, QPointF origin, double furthest, double spread)
{
    requireSpread(spread);
    if (!(furthest > 0.0)) {
        return 0.0;
    }
    const QPointF d = centre - origin;
    return spread * std::clamp(std::hypot(d.x(), d.y()) / furthest, 0.0, 1.0);
}

double cascadeOffsetWeight(double s, double delay, double spread)
{
    requireSpread(spread);
    const double clamped = std::clamp(s, 0.0, 1.0);
    const double local = std::clamp((clamped - delay) / (1.0 - spread), 0.0, 1.0);
    return local * local * (3.0 - 2.0 * local) - clamped;
}

}
