#include "layout/engine/engineprivate.h"

#include "config/log.h"

namespace Konveyor::Layout
{

void Engine::Private::updateDropHint()
{
    for (Monitor &monitor : monitors) {
        monitor.dropHint.reset();
    }
    if (windowDrag && windowDrag->canvas) {
        if (Monitor *monitor = monitorByName(windowDrag->output)) {
            updateCanvasDropHint(*monitor);
        }
        return;
    }
    if (!windowDrag || !windowDrag->moving) {
        return;
    }
    Monitor *monitor = monitorByName(windowDrag->output);
    if (!monitor) {
        return;
    }
    const QPointF local = windowDrag->pointerPos;
    const Monitor::InsertTarget insertTarget = dragInsertTarget(*monitor);
    DropHint hint;
    hint.workspace = insertTarget.workspace;
    if (windowDrag->isFloating) {
        hint.position = {DropSlot::Kind::Floating, 0, 0};
    } else if (insertTarget.workspace.existing) {
        const auto idx = monitor->indexOfWorkspace(insertTarget.workspace.id);
        hint.position = idx ? monitor->workspaces()[*idx].tiledDropSlotAt(
                                  local - QPointF(0.0, insertTarget.workspaceY), windowDrag->tile->window().rules().columnPosition)
                            : DropSlot();
    }
    monitor->dropHint = hint;
}

void Engine::Private::updateCanvasDropHint(Monitor &monitor)
{
    WindowDrag &move = *windowDrag;
    move.canvasSlot.reset();
    const std::optional<std::size_t> idx = move.targetWorkspace ? monitor.indexOfWorkspace(*move.targetWorkspace) : std::nullopt;
    Workspace *source = workspaceOf(move.window);
    const Tile *tile = source ? source->tileFor(move.window) : nullptr;
    if (!idx || !tile) {
        return;
    }
    const DropWorkspace workspace {true, *move.targetWorkspace, 0};
    if (move.isFloating) {
        monitor.dropHint = DropHint {workspace, {DropSlot::Kind::Floating, 0, 0}};
        return;
    }
    const double workspaceY = workspaceRenderOffsets(monitor)[*idx];
    move.canvasSlot = monitor.workspaces()[*idx].canvasDropSlotAt(
        move.pointerPos - QPointF(0.0, workspaceY), move.window, tile->window().rules().columnPosition);
    if (move.canvasSlot) {
        monitor.dropHint = DropHint {workspace, *move.canvasSlot};
    }
}

void Engine::setWindowDragWorkspace(std::optional<WorkspaceId> workspace)
{
    if (!d->windowDrag) {
        return;
    }
    d->windowDrag->targetWorkspace = workspace;
    d->updateDropHint();
}

Monitor::InsertTarget Engine::Private::dragInsertTarget(const Monitor &monitor) const
{
    if (windowDrag->targetWorkspace) {
        if (const auto idx = monitor.indexOfWorkspace(*windowDrag->targetWorkspace)) {
            return {DropWorkspace {true, *windowDrag->targetWorkspace, 0}, workspaceRenderOffsets(monitor)[*idx]};
        }
        qCCritical(lcKonveyor) << "konveyor: the dragged window's target workspace" << *windowDrag->targetWorkspace << "is not on"
                               << monitor.outputName() << "so the drop follows the pointer";
    }
    return monitor.insertTargetAt(windowDrag->pointerPos, usesWorkspaceMotion(monitor));
}

}
