#include "layout/engine/engineprivate.h"

namespace Konveyor::Layout
{

namespace
{

QList<WindowId> windowsOf(const Workspace &workspace)
{
    QList<WindowId> ids;
    for (const Column &column : workspace.scrolling().columns()) {
        for (const Tile &tile : column.tiles) {
            ids.append(tile.id());
        }
    }
    for (const Tile &tile : workspace.floating().tiles()) {
        ids.append(tile.id());
    }
    return ids;
}

}

QList<WorkspaceStack> Engine::workspaceStacks() const
{
    QList<WorkspaceStack> stacks;
    for (const Monitor &monitor : d->monitors) {
        const OutputInfo info = d->outputInfos.value(monitor.outputName());
        const std::vector<double> offsets = d->workspaceRenderOffsets(monitor);
        const QPointF origin = info.geometry.topLeft();
        WorkspaceStack stack;
        stack.output = monitor.outputName();
        stack.geometry = info.geometry;
        stack.workArea = info.workArea;
        stack.heightWithGap = monitor.workspaceHeightWithGap();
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
            entry.realOrigin = origin + QPointF(0.0, offsets[idx]);
            entry.windows = windowsOf(workspace);
            stack.workspaces.append(entry);
        }
        stacks.append(stack);
    }
    return stacks;
}

}
