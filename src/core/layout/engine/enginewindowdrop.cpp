#include "layout/engine/engineprivate.h"

#include "config/log.h"

#include <algorithm>
#include <utility>

namespace Konveyor::Layout
{

void Engine::Private::dropInteractiveTile(Monitor &monitor, const Monitor::InsertTarget &insertTarget)
{
    WindowDrag &move = *windowDrag;
    std::size_t workspaceIndex = 0;
    if (insertTarget.workspace.existing) {
        workspaceIndex = monitor.indexOfWorkspace(insertTarget.workspace.id).value_or(monitor.activeWorkspaceIndex());
    } else {
        const std::size_t requested = insertTarget.workspace.newAt;
        if (monitor.options()->layout.emptyWorkspaceAboveFirst && requested == 0) {
            workspaceIndex = 0;
        } else if (monitor.workspaces().size() - 1 <= requested) {
            workspaceIndex = monitor.workspaces().size() - 1;
        } else {
            monitor.insertEmptyWorkspace(requested);
            workspaceIndex = requested;
        }
    }

    const DropSlot position = move.isFloating
        ? DropSlot {DropSlot::Kind::Floating, 0, 0}
        : monitor.workspaces()[workspaceIndex].tiledDropSlotAt(
              move.pointerPos - QPointF(0.0, insertTarget.workspaceY), move.tile->window().rules().columnPosition);
    placeDroppedTile(monitor, workspaceIndex, position, insertTarget.workspaceY, true);
}

void Engine::Private::placeDroppedTile(
    Monitor &monitor, std::size_t workspaceIndex, const DropSlot &position, double workspaceY, bool activate)
{
    WindowDrag &move = *windowDrag;
    const QPointF renderLoc = move.renderLocation();
    Tile tile = std::move(*move.tile);
    move.tile.reset();
    tile.fadeOpacity(tile.alpha(), 1.0, options->animations.windowMovement);
    const WorkspaceId workspaceId = monitor.workspaces()[workspaceIndex].id();

    if (position.kind == DropSlot::Kind::InColumn) {
        monitor.insertIntoColumn(workspaceIndex, position.column, position.tile, std::move(tile), activate, activate);
        return;
    }
    if (position.kind == DropSlot::Kind::Floating) {
        tile.savedFloatingPosition
            = monitor.workspaces()[workspaceIndex].floating().absoluteToRelative(renderLoc - QPointF(0.0, workspaceY));
        if (const auto size = tile.window().pendingSize()) {
            tile.savedFloatingSize = size;
        }
    }
    MonitorAddRequest request;
    request.target = MonitorAddTarget::onWorkspace(
        workspaceId, position.kind == DropSlot::Kind::NewColumn ? std::optional<std::size_t>(position.column) : std::nullopt);
    request.activate = activate ? Activation::Always : Activation::Never;
    request.allowActivateWorkspace = activate;
    request.width = move.width;
    request.fillsWidth = move.fillsWidth;
    request.isFloating = move.isFloating;
    monitor.addTile(std::move(tile), request);
}

void Engine::Private::finishCanvasDrag(WindowDrag move)
{
    Monitor *monitor = monitorByName(move.output);
    Workspace *source = workspaceOf(move.window);
    if (!monitor || !source) {
        qCWarning(lcKonveyor) << "konveyor: the window" << move.window << "dragged on the overview is gone, so nothing moves";
        return;
    }
    if (!move.targetWorkspace) {
        qCWarning(lcKonveyor) << "konveyor: the overview drag of window" << move.window << "ended over no workspace row, so nothing moves";
        return;
    }
    const WorkspaceId targetId = *move.targetWorkspace;
    const std::optional<std::size_t> before = monitor->indexOfWorkspace(targetId);
    if (!before) {
        qCWarning(lcKonveyor) << "konveyor: the workspace" << targetId << "the window" << move.window << "was dropped on is not on"
                              << move.output << "so nothing moves";
        return;
    }
    if (!move.isFloating && !move.canvasSlot) {
        return;
    }
    const std::optional<CanvasAnchor> anchor
        = move.isFloating ? std::nullopt : std::optional(monitor->workspaces()[*before].canvasAnchor(*move.canvasSlot, move.window));
    const QList<std::pair<WorkspaceId, ViewHold>> holds {
        {source->id(), source->holdView()}, {targetId, monitor->workspaces()[*before].holdView()}};
    windowDrag = std::move(move);
    if (!liftDraggedTile()) {
        return;
    }
    const std::size_t index = *monitor->indexOfWorkspace(targetId);
    const DropSlot position = anchor ? monitor->workspaces()[index].canvasSlot(*anchor) : DropSlot {DropSlot::Kind::Floating, 0, 0};
    placeDroppedTile(*monitor, index, position, workspaceRenderOffsets(*monitor)[index], false);
    windowDrag.reset();
    for (const auto &[id, hold] : holds) {
        if (Workspace *workspace = workspaceById(id)) {
            workspace->keepView(hold);
        }
    }
    for (Monitor &each : monitors) {
        each.pruneWorkspaces();
    }
}

void Engine::Private::interactiveMoveFinish()
{
    if (!windowDrag) {
        return;
    }
    stopEdgeScroll();

    WindowDrag move = std::move(*windowDrag);
    windowDrag.reset();
    if (move.canvas) {
        finishCanvasDrag(std::move(move));
        return;
    }
    if (!move.moving || !move.tile) {
        if (Workspace *workspace = workspaceOf(move.window)) {
            if (Tile *tile = workspace->tileFor(move.window)) {
                const QPointF offset = tile->dragOffset;
                tile->dragOffset = QPointF();
                tile->slideFrom(offset);
            }
            workspace->activateWindow(move.window);
        }
        return;
    }

    windowDrag = std::move(move);
    if (const auto idx = monitorIndexByName(windowDrag->output)) {
        activeMonitorIndex = *idx;
    }
    if (Monitor *monitor = activeMonitor()) {
        dropInteractiveTile(*monitor, dragInsertTarget(*monitor));
    }
    windowDrag.reset();
}

void Engine::Private::dropDraggedWindow(std::optional<WindowId> window)
{
    if (windowDrag && window == windowDrag->window && windowDrag->canvas) {
        windowDrag.reset();
    } else if (windowDrag && window == windowDrag->window) {
        interactiveMoveFinish();
    }
}

void Engine::releaseCanvasViews()
{
    for (Workspace *workspace : d->allWorkspaces()) {
        workspace->releaseView();
    }
    d->refresh();
}

void Engine::endWindowDrag()
{
    d->interactiveMoveFinish();
    d->refresh();
}

void Engine::Private::returnDraggedTile(WindowDrag &move)
{
    DragOrigin origin = move.origin;
    Monitor *monitor = monitorByName(origin.output);
    if (!monitor) {
        monitor = activeMonitor();
    }
    if (!monitor) {
        return;
    }
    if (!workspaceById(origin.placement.workspace)) {
        const std::size_t last = monitor->workspaces().size() - 1;
        const std::size_t index = std::min(origin.workspaceIndex, last);
        if (monitor->options()->layout.fixedWorkspaceCount == 0 && index < last) {
            monitor->insertEmptyWorkspace(index);
        }
        origin.placement.workspace = monitor->workspaces()[index].id();
    }
    Tile tile = std::move(*move.tile);
    tile.fadeOpacity(tile.alpha(), 1.0, options->animations.windowMovement);
    const Activation activation = origin.focused ? Activation::Always : Activation::Never;
    NewWindowPlan plan;
    plan.activate = activation;
    plan.isFloating = origin.placement.isFloating;
    MonitorAddRequest request;
    request.activate = activation;
    request.width = move.width;
    request.fillsWidth = move.fillsWidth;
    request.isFloating = origin.placement.isFloating;
    if (placeRestored(tile, plan, origin.placement, request)) {
        return;
    }
    for (Monitor &each : monitors) {
        if (each.indexOfWorkspace(origin.placement.workspace)) {
            each.addTile(std::move(tile), request);
            return;
        }
    }
}

void Engine::cancelWindowDrag()
{
    if (d->windowDrag && d->windowDrag->canvas) {
        d->windowDrag.reset();
        d->refresh();
        return;
    }
    if (!d->windowDrag || !d->windowDrag->moving || !d->windowDrag->tile) {
        endWindowDrag();
        return;
    }
    d->stopEdgeScroll();
    WindowDrag move = std::move(*d->windowDrag);
    d->windowDrag.reset();
    d->returnDraggedTile(move);
    Workspace *workspace = d->workspaceOf(move.window);
    if (workspace && move.origin.mode == WindowMode::Fullscreen) {
        workspace->setFullscreen(move.window, true);
    } else if (workspace && move.origin.mode == WindowMode::Maximized) {
        workspace->setMaximized(move.window, true);
    }
    if (workspace) {
        d->restorePresentation(*workspace, move.window, move.origin.placement);
    }
    d->refresh();
}

}
