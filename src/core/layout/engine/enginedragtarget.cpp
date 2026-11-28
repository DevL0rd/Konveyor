#include "layout/engine/engineprivate.h"

#include "config/log.h"

namespace Konveyor::Layout
{

void Engine::Private::updateDropHint()
{
    for (Monitor &monitor : monitors) {
        monitor.dropHint.reset();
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
