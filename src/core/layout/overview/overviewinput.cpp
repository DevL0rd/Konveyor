#include "layout/overview/overviewinput.h"

#include <algorithm>
#include <limits>

namespace Konveyor::Layout
{

std::optional<int> overviewCycledTarget(int current, int count, bool forward)
{
    if (count <= 0) {
        return std::nullopt;
    }
    if (current < 0 || current >= count) {
        return forward ? 0 : count - 1;
    }
    return forward ? (current + 1) % count : (current + count - 1) % count;
}

std::optional<int> overviewCardIndexAt(const QList<QRectF> &cards, const QPointF &point)
{
    for (qsizetype index = 0; index < cards.size(); ++index) {
        if (cards.at(index).contains(point)) {
            return static_cast<int>(index);
        }
    }
    return std::nullopt;
}

int overviewNearestCardIndex(const QList<QRectF> &cards, const QPointF &point)
{
    if (cards.isEmpty()) {
        return -1;
    }
    int best = 0;
    double bestDistance = std::numeric_limits<double>::max();
    for (qsizetype index = 0; index < cards.size(); ++index) {
        const QRectF &card = cards.at(index);
        double distance = 0.0;
        if (point.y() < card.top()) {
            distance = card.top() - point.y();
        } else if (point.y() > card.bottom()) {
            distance = point.y() - card.bottom();
        }
        if (distance < bestDistance) {
            bestDistance = distance;
            best = static_cast<int>(index);
        }
    }
    return best;
}

int overviewReorderIndex(const QList<QRectF> &cards, double y)
{
    if (cards.isEmpty()) {
        return -1;
    }
    int slot = 0;
    for (const QRectF &card : cards) {
        if (y >= card.center().y()) {
            ++slot;
        }
    }
    return std::clamp(slot, 0, static_cast<int>(cards.size()) - 1);
}

}
