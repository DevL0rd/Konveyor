#include "layout/strip/columnstrip.h"

#include "layout/common/geometry.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

namespace Konveyor::Layout
{

namespace
{

constexpr double StackBand = 0.25;

struct OwnTile
{
    std::size_t column = 0;
    std::size_t tile = 0;
    bool alone = false;
};

struct TileBand
{
    std::size_t tile = 0;
    bool above = false;
    bool below = false;
};

enum class StackHit
{
    None,
    Blocked,
    Slot
};

struct StackDrop
{
    StackHit hit = StackHit::None;
    std::size_t tile = 0;
};

std::size_t nearestBoundary(const std::vector<double> &offsets, double x)
{
    std::size_t best = 0;
    for (std::size_t i = 1; i < offsets.size(); ++i) {
        if (std::abs(offsets[i] - x) < std::abs(offsets[best] - x)) {
            best = i;
        }
    }
    return best;
}

std::optional<std::size_t> columnAt(const std::vector<Column> &columns, const std::vector<double> &offsets, double x)
{
    for (std::size_t c = 0; c < columns.size(); ++c) {
        if (x >= offsets[c] && x < offsets[c] + columns[c].width()) {
            return c;
        }
    }
    return std::nullopt;
}

std::optional<TileBand> tileBandAt(const Column &column, double y)
{
    const std::vector<QPointF> tops = column.tilePositions();
    for (std::size_t t = 0; t < column.tiles.size(); ++t) {
        if (column.isTabbed() && t != column.activeTileIndex) {
            continue;
        }
        const double top = tops[t].y();
        const double height = column.tiles[t].pendingOuterSize().height();
        if (y >= top && y < top + height) {
            return TileBand {t, y < top + height * StackBand, y >= top + height * (1.0 - StackBand)};
        }
    }
    return std::nullopt;
}

StackDrop stackDropAt(const Column &column, std::size_t index, double y, const std::optional<OwnTile> &own, bool pinAllows)
{
    const std::optional<TileBand> band = tileBandAt(column, y);
    if (!band) {
        return {};
    }
    const bool ownColumn = own && own->column == index;
    if (ownColumn && own->tile == band->tile) {
        return {StackHit::Blocked};
    }
    if ((!band->above && !band->below) || !pinAllows) {
        return {};
    }
    const std::size_t at = band->above ? band->tile : band->tile + 1;
    if (ownColumn && (at == own->tile || at == own->tile + 1)) {
        return {StackHit::Blocked};
    }
    return {StackHit::Slot, at};
}

std::optional<CanvasAnchor> anchorInColumn(const Column &column, std::size_t tile, WindowId dragged)
{
    for (std::size_t t = tile; t < column.tiles.size(); ++t) {
        if (column.tiles[t].id() != dragged) {
            return CanvasAnchor {CanvasAnchor::Kind::Above, column.tiles[t].id()};
        }
    }
    for (std::size_t t = tile; t > 0; --t) {
        if (column.tiles[t - 1].id() != dragged) {
            return CanvasAnchor {CanvasAnchor::Kind::Below, column.tiles[t - 1].id()};
        }
    }
    return std::nullopt;
}

}

std::optional<DropSlot> ColumnStrip::canvasDropSlotAt(QPointF pos, WindowId dragged, std::optional<Config::ColumnPosition> movingPin) const
{
    if (m_columns.empty()) {
        return DropSlot {DropSlot::Kind::NewColumn, 0, 0};
    }
    if (wrapsColumns()) {
        movingPin = std::nullopt;
    }
    const double period = wrapPeriod();
    const double x = nearestPeriodCopy(pos.x() + scrollPosition(), period / 2.0, period);
    const std::vector<double> offsets = columnOffsets();
    std::optional<OwnTile> own;
    if (const std::optional<Location> at = locate(dragged)) {
        own = OwnTile {at->column, at->tile, m_columns[at->column].tiles.size() == 1};
    }
    if (const std::optional<std::size_t> index = columnAt(m_columns, offsets, x)) {
        const Column &column = m_columns[*index];
        const StackDrop drop = stackDropAt(column, *index, pos.y(), own, !movingPin || column.pinnedPosition() == movingPin);
        if (drop.hit == StackHit::Blocked) {
            return std::nullopt;
        }
        if (drop.hit == StackHit::Slot) {
            return DropSlot {DropSlot::Kind::InColumn, *index, drop.tile};
        }
    }
    const std::size_t boundary = allowedColumnIndex(movingPin, nearestBoundary(offsets, x), std::nullopt);
    if (own && own->alone && (boundary == own->column || boundary == own->column + 1)) {
        return std::nullopt;
    }
    return DropSlot {DropSlot::Kind::NewColumn, boundary, 0};
}

CanvasAnchor ColumnStrip::canvasAnchor(DropSlot slot, WindowId dragged) const
{
    if (slot.kind == DropSlot::Kind::InColumn) {
        if (const std::optional<CanvasAnchor> anchor = anchorInColumn(m_columns[slot.column], slot.tile, dragged)) {
            return *anchor;
        }
    }
    for (std::size_t c = slot.column; c < m_columns.size(); ++c) {
        for (const Tile &tile : m_columns[c].tiles) {
            if (tile.id() != dragged) {
                return {CanvasAnchor::Kind::BeforeColumn, tile.id()};
            }
        }
    }
    return {CanvasAnchor::Kind::End, 0};
}

DropSlot ColumnStrip::canvasSlot(CanvasAnchor anchor) const
{
    if (anchor.kind == CanvasAnchor::Kind::End) {
        return DropSlot {DropSlot::Kind::NewColumn, m_columns.size(), 0};
    }
    const std::optional<Location> at = locate(anchor.window);
    if (!at) {
        throw std::logic_error("the drop anchor window " + std::to_string(anchor.window) + " is not in this row");
    }
    switch (anchor.kind) {
    case CanvasAnchor::Kind::BeforeColumn:
        return DropSlot {DropSlot::Kind::NewColumn, at->column, 0};
    case CanvasAnchor::Kind::Above:
        return DropSlot {DropSlot::Kind::InColumn, at->column, at->tile};
    case CanvasAnchor::Kind::Below:
        return DropSlot {DropSlot::Kind::InColumn, at->column, at->tile + 1};
    case CanvasAnchor::Kind::End:
        break;
    }
    return DropSlot {DropSlot::Kind::NewColumn, m_columns.size(), 0};
}

ViewHold ColumnStrip::holdView() const
{
    ViewHold hold;
    hold.position = scrollPosition();
    for (const ColumnRef &ref : renderedColumns()) {
        hold.columns.emplace_back(ref.column->id(), ref.pos.x());
    }
    return hold;
}

void ColumnStrip::keepView(const ViewHold &hold)
{
    if (hold.columns.empty()) {
        return;
    }
    m_viewKept = true;
    if (m_columns.empty()) {
        return;
    }
    m_scroll.setIdle(hold.position - columnOffset(m_activeColumnIndex));
    for (Column &column : m_columns) {
        const auto before = std::ranges::find(hold.columns, column.id(), &std::pair<quint64, double>::first);
        const std::optional<QPointF> now = columnRenderPosition(column.id());
        if (before != hold.columns.end() && now) {
            column.slideXFrom(before->second - now->x());
        }
    }
}

void ColumnStrip::releaseView()
{
    m_viewKept = false;
}

}
