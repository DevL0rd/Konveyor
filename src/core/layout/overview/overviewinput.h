#pragma once

#include <QList>
#include <QPointF>
#include <QRectF>

#include <optional>

namespace Konveyor::Layout
{

enum class OverviewDirection
{
    Left,
    Right,
    Up,
    Down
};

std::optional<int> overviewCycledTarget(int current, int count, bool forward);

std::optional<int> overviewCardIndexAt(const QList<QRectF> &cards, const QPointF &point);
int overviewNearestCardIndex(const QList<QRectF> &cards, const QPointF &point);
// Card index a pointer at the given vertical position would drop into.
int overviewReorderIndex(const QList<QRectF> &cards, double y);

}
