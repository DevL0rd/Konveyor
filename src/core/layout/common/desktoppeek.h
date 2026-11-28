#pragma once

#include <QPointF>
#include <QRectF>

#include <optional>

namespace Konveyor::Layout
{

enum class PeekSide
{
    Left,
    Right
};

class PeekAside
{
public:
    void begin(bool pointerInside);
    void frameChanged(QPointF pointer, const QRectF &frame);
    std::optional<PeekSide> pointerAt(QPointF pointer, const QRectF &frame, const QRectF &workArea);

private:
    bool m_inside = false;
    bool m_moved = false;
};

QRectF peekFrame(const QRectF &frame, const QRectF &workArea, PeekSide side, double minWidth, double gap);

}
