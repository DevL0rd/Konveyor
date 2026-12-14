#include "layout/engine/engineprivate.h"

#include "layout/common/geometry.h"

#include <algorithm>
#include <utility>

namespace Konveyor::Layout
{

namespace
{

constexpr double DragDetachDistanceSq = 256.0 * 256.0;
constexpr double DraggedWindowOpacity = 0.75;
constexpr ElasticLimit DragDetachResistance {1.0, 0.5};

}

QPointF WindowDrag::renderLocation() const
{
    if (!tile && canvas) {
        return pointerPos - QPointF(pointerRatio.x() * canvasSize.width(), pointerRatio.y() * canvasSize.height()) - canvasOffset;
    }
    if (!tile) {
        return pointerPos;
    }
    const QSizeF size = tile->windowSize();
    const QPointF offset(pointerRatio.x() * size.width(), pointerRatio.y() * size.height());
    return pointerPos - offset - tile->windowOffset();
}

bool Engine::beginWindowDrag(WindowId id, const QPointF &pointer, const WindowDragOptions &options)
{
    if (d->windowDrag) {
        return false;
    }
    Monitor *monitor = d->monitorOf(id);
    Workspace *workspace = d->workspaceOf(id);
    if (!monitor || !workspace) {
        return false;
    }
    const Tile *tile = workspace->tileFor(id);
    const auto tilePos = workspace->tileRenderPosition(id);
    const std::optional<RestorePlacement> origin = placementOf(id);
    if (!tile || !tilePos || !origin) {
        return false;
    }

    workspace->tileFor(id)->window().setOpenPlacementPending(false);

    WindowDrag move;
    move.window = id;
    move.canvas = options.canvas;
    move.canvasSize = tile->windowSize();
    move.canvasOffset = tile->windowOffset();
    move.origin
        = {*origin, monitor->outputName(), *monitor->indexOfWorkspace(workspace->id()), tile->window().requestedMode(), d->focused == id};
    move.output = monitor->outputName();
    move.pointerPos = pointer - d->originOf(move.output);
    move.lastPointer = pointer;
    move.isFloating = workspace->isFloating(id);
    const QPointF within = move.pointerPos - *tilePos - tile->windowOffset();
    const QSizeF size = tile->windowSize();
    move.pointerRatio = QPointF(
        std::clamp(within.x() / std::max(size.width(), 1.0), 0.0, 1.0), std::clamp(within.y() / std::max(size.height(), 1.0), 0.0, 1.0));
    d->windowDrag = move;
    if (!move.isFloating && !move.canvas) {
        d->beginDragEdgeScroll();
    }
    return true;
}

bool Engine::Private::liftDraggedTile()
{
    WindowDrag &move = *windowDrag;
    Workspace *workspace = workspaceOf(move.window);
    if (!workspace) {
        windowDrag.reset();
        return false;
    }
    workspace->setFullscreen(move.window, false);
    workspace->setMaximized(move.window, false);
    workspace = workspaceOf(move.window);
    if (!workspace) {
        windowDrag.reset();
        return false;
    }

    DetachedTile removed = workspace->removeTile(move.window);
    removed.tile.stopSlides();
    removed.tile.dragOffset = QPointF();
    move.width = removed.width;
    move.fillsWidth = removed.fillsWidth;
    move.isFloating = removed.isFloating;
    move.tile = std::move(removed.tile);
    return true;
}

void Engine::Private::beginInteractiveMoving(const QString &output)
{
    if (!liftDraggedTile()) {
        return;
    }
    WindowDrag &move = *windowDrag;
    if (!move.isFloating) {
        move.tile->fadeOpacity(1.0, DraggedWindowOpacity, options->animations.windowMovement);
        move.tile->keepFadeAfterFinish();
    }
    move.moving = true;
    move.output = output;
    if (const auto idx = monitorIndexByName(output)) {
        activeMonitorIndex = *idx;
    }
    for (Monitor &monitor : monitors) {
        monitor.pruneWorkspaces();
    }
}

void Engine::updateWindowDrag(const QPointF &pointer, const QString &output)
{
    if (!d->windowDrag) {
        return;
    }
    WindowDrag &move = *d->windowDrag;
    const QPointF delta = pointer - move.lastPointer;
    move.lastPointer = pointer;

    if (move.canvas) {
        if (d->monitorIndexByName(output)) {
            move.output = output;
        }
        move.pointerPos = pointer - d->originOf(move.output);
        d->updateDropHint();
        return;
    }
    if (!move.moving) {
        d->pullDraggedTile(delta, output);
        if (!d->windowDrag) {
            return;
        }
    } else if (move.output != output) {
        if (const auto idx = d->monitorIndexByName(output)) {
            move.output = output;
            d->activeMonitorIndex = *idx;
        }
    }
    move.pointerPos = pointer - d->originOf(move.output);
    d->scrollDragEdges();
    d->updateDropHint();
}

void Engine::Private::pullDraggedTile(QPointF delta, const QString &output)
{
    WindowDrag &move = *windowDrag;
    move.pointerDelta += delta;
    const double squared = QPointF::dotProduct(move.pointerDelta, move.pointerDelta);
    const double factor = DragDetachResistance.band(squared / DragDetachDistanceSq);
    if (Workspace *workspace = workspaceOf(move.window)) {
        if (Tile *tile = workspace->tileFor(move.window)) {
            tile->dragOffset = move.pointerDelta * factor;
        }
    }
    if (move.isFloating || squared >= DragDetachDistanceSq) {
        beginInteractiveMoving(output);
    }
}

void Engine::Private::scrollDragEdges()
{
    if (!windowDrag->moving || windowDrag->isFloating) {
        return;
    }
    if (Monitor *monitor = monitorByName(windowDrag->output)) {
        edgeScrollAt(*monitor, windowDrag->pointerPos);
    }
}

void Engine::Private::beginDragEdgeScroll()
{
    for (Monitor &monitor : monitors) {
        for (Workspace &workspace : monitor.workspaces()) {
            workspace.beginEdgeScroll();
        }
    }
}

void Engine::Private::moveDragToActiveOutput()
{
    const Monitor *monitor = activeMonitor();
    const QSizeF size = monitor->area().viewSize;
    windowDrag->output = monitor->outputName();
    windowDrag->pointerPos
        = QPointF(std::clamp(windowDrag->pointerPos.x(), 0.0, size.width()), std::clamp(windowDrag->pointerPos.y(), 0.0, size.height()));
    updateDropHint();
}

void Engine::Private::placeDragPointerOnFloatingTile()
{
    WindowDrag &move = *windowDrag;
    const Monitor *monitor = monitorOf(move.window);
    Workspace *workspace = workspaceOf(move.window);
    const Tile *tile = workspace ? workspace->tileFor(move.window) : nullptr;
    const auto tilePos = workspace ? workspace->tileRenderPosition(move.window) : std::nullopt;
    if (!monitor || !tile || !tilePos) {
        return;
    }
    const QSizeF size = tile->windowSize();
    move.output = monitor->outputName();
    move.pointerPos
        = *tilePos + tile->windowOffset() + QPointF(move.pointerRatio.x() * size.width(), move.pointerRatio.y() * size.height());
}

void Engine::Private::setDragFloating(bool floating)
{
    if (windowDrag && windowDrag->canvas) {
        return;
    }
    if (windowDrag && !windowDrag->moving) {
        if (windowDrag->isFloating) {
            placeDragPointerOnFloatingTile();
        }
        beginInteractiveMoving(windowDrag->output);
    }
    if (!windowDrag || !windowDrag->tile || windowDrag->isFloating == floating) {
        return;
    }
    WindowDrag &move = *windowDrag;
    move.isFloating = floating;
    if (floating) {
        FloatingLayer::prepareTileSize(*move.tile);
        move.tile->fadeOpacity(DraggedWindowOpacity, 1.0, options->animations.windowMovement);
    } else {
        beginDragEdgeScroll();
        move.tile->fadeOpacity(1.0, DraggedWindowOpacity, options->animations.windowMovement);
        move.tile->keepFadeAfterFinish();
    }
    updateDropHint();
}

bool Engine::toggleWindowDragFloating()
{
    if (!d->windowDrag) {
        return false;
    }
    d->setDragFloating(!d->windowDrag->isFloating);
    d->refresh();
    return true;
}

}
