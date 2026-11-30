#include "layout/engine/engineprivate.h"

#include "layout/common/geometry.h"

#include <QHash>

namespace Konveyor::Layout
{

namespace
{

QList<StackWindow> windowsOf(
    const Workspace &workspace, const QHash<WindowId, WindowState> &states, QPointF shift, std::optional<WindowId> lifted)
{
    QList<StackWindow> windows;
    const auto append = [&](const Tile &tile) {
        const auto state = states.constFind(tile.id());
        if (state == states.constEnd() || tile.id() == lifted) {
            return;
        }
        windows.append({tile.id(), state->renderFrame.translated(shift), state->isFloating, state->onAllDesktops});
    };
    for (const Column &column : workspace.scrolling().columns()) {
        for (const Tile &tile : column.tiles) {
            append(tile);
        }
    }
    for (const Tile &tile : workspace.floating().tiles()) {
        append(tile);
    }
    return windows;
}

}

std::optional<StackDrag> Engine::Private::stackDrag(
    const Monitor &monitor, const QHash<WindowId, WindowState> &states, QPointF origin) const
{
    const bool carried = windowDrag && ((windowDrag->moving && windowDrag->tile) || windowDrag->canvas);
    if (!carried || windowDrag->output != monitor.outputName()) {
        return std::nullopt;
    }
    const auto state = states.constFind(windowDrag->window);
    if (state == states.constEnd()) {
        return std::nullopt;
    }
    const QRectF frame = windowDrag->canvas ? QRectF(windowDrag->renderLocation() + windowDrag->canvasOffset, windowDrag->canvasSize)
                                            : state->renderFrame.translated(-origin);
    const Monitor::InsertTarget target = dragInsertTarget(monitor);
    const std::optional<std::size_t> idx
        = target.workspace.existing ? monitor.indexOfWorkspace(target.workspace.id) : std::optional(monitor.activeWorkspaceIndex());
    if (!idx) {
        return std::nullopt;
    }
    return StackDrag {static_cast<int>(*idx), {windowDrag->window, frame, windowDrag->isFloating, false}};
}

QList<WorkspaceStack> Engine::workspaceStacks() const
{
    QHash<WindowId, WindowState> states;
    for (const WindowState &state : windowStates()) {
        states.insert(state.id, state);
    }
    const std::optional<WindowId> lifted = d->windowDrag && d->windowDrag->canvas ? std::optional(d->windowDrag->window) : std::nullopt;
    QList<WorkspaceStack> stacks;
    for (const Monitor &monitor : d->monitors) {
        const OutputInfo info = d->outputInfos.value(monitor.outputName());
        const std::vector<double> offsets = d->workspaceRenderOffsets(monitor);
        const QPointF origin = info.geometry.topLeft();
        const Options &options = *monitor.activeWorkspace().options();
        const double gap = options.layout.gaps;
        const QRectF working = workAreaWithStruts(monitor.area().workingArea, monitor.area().scale, options.layout.struts);
        WorkspaceStack stack;
        stack.output = monitor.outputName();
        stack.geometry = info.geometry;
        stack.workArea = info.workArea;
        stack.tileArea = working.adjusted(gap, gap, -gap, -gap);
        stack.gap = gap;
        stack.position = monitor.visibleWorkspacePosition();
        stack.activeIndex = static_cast<int>(monitor.activeWorkspaceIndex()) + 1;
        for (std::size_t idx = 0; idx < monitor.workspaces().size(); ++idx) {
            const Workspace &workspace = monitor.workspaces()[idx];
            StackWorkspace entry;
            entry.id = workspace.id();
            entry.index = static_cast<int>(idx) + 1;
            entry.name = workspace.name();
            entry.isActive = idx == monitor.activeWorkspaceIndex();
            entry.isEmpty = !workspace.hasWindows();
            entry.windows = windowsOf(workspace, states, -(origin + QPointF(0.0, offsets[idx])), lifted);
            stack.workspaces.append(entry);
        }
        stack.dropHint = d->dropHintSlot(monitor);
        stack.dragged = d->stackDrag(monitor, states, origin);
        stacks.append(stack);
    }
    return stacks;
}

}
