#include "layout/common/desktoppeek.h"

#include <algorithm>

namespace Konveyor::Layout
{

void PeekAside::begin(bool pointerInside)
{
    m_inside = pointerInside;
    m_moved = false;
}

void PeekAside::frameChanged(QPointF pointer, const QRectF &frame)
{
    m_inside = frame.contains(pointer);
}

std::optional<PeekSide> PeekAside::pointerAt(QPointF pointer, const QRectF &frame, const QRectF &workArea)
{
    const bool inside = frame.contains(pointer);
    const bool entered = !m_inside && inside;
    const bool left = m_inside && !inside;
    m_inside = inside;
    if (entered) {
        m_moved = true;
        return pointer.x() < workArea.center().x() ? PeekSide::Right : PeekSide::Left;
    }
    if (m_moved || !left) {
        return std::nullopt;
    }
    m_moved = true;
    if (pointer.x() < frame.left()) {
        return PeekSide::Right;
    }
    if (pointer.x() > frame.right()) {
        return PeekSide::Left;
    }
    return pointer.x() < workArea.center().x() ? PeekSide::Right : PeekSide::Left;
}

QRectF peekFrame(const QRectF &frame, const QRectF &workArea, PeekSide side, double minWidth, double gap)
{
    const double half = (workArea.width() - (3.0 * gap)) / 2.0;
    const double width = frame.width() > half ? std::min(std::max(half, minWidth), workArea.width()) : frame.width();
    const double x = side == PeekSide::Left ? workArea.left() + gap : std::max(workArea.left(), workArea.right() - gap - width);
    return {x, frame.top(), width, frame.height()};
}

}
