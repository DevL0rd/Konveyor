#include "layout/engine/engineprivate.h"

namespace Konveyor::Layout
{

QList<OutputState> Engine::outputStates() const
{
    QList<OutputState> states;
    for (const Monitor &monitor : d->monitors) {
        OutputState state;
        state.name = monitor.outputName();
        state.transitionProgress
            = d->usesWorkspaceMotion(monitor) ? monitor.transitionProgress() : static_cast<double>(monitor.activeWorkspaceIndex());
        const Config::InsertHint &hint = monitor.options()->layout.insertHint;
        state.dropHintPaint = {hint.paint.source, hint.paint.color, hint.paint.gradient};
        state.backgroundColor = monitor.activeWorkspace().options()->layout.backgroundColor;
        state.dropHint = d->dropHintRect(monitor);
        states.append(state);
    }
    return states;
}

std::optional<StackDropHint> Engine::Private::dropHintSlot(const Monitor &monitor) const
{
    if (!monitor.dropHint || !monitor.options()->layout.insertHint.enabled) {
        return std::nullopt;
    }
    const DropHint &hint = *monitor.dropHint;
    if (!hint.workspace.existing) {
        return std::nullopt;
    }
    const auto idx = monitor.indexOfWorkspace(hint.workspace.id);
    if (!idx) {
        return std::nullopt;
    }
    const auto area = monitor.workspaces()[*idx].dropSlotRect(hint.position);
    if (!area) {
        return std::nullopt;
    }
    return StackDropHint {static_cast<int>(*idx), *area};
}

std::optional<QRectF> Engine::Private::dropHintRect(const Monitor &monitor) const
{
    const std::optional<StackDropHint> slot = dropHintSlot(monitor);
    if (!slot) {
        return std::nullopt;
    }
    const std::vector<double> offsets = workspaceRenderOffsets(monitor);
    return slot->frame.translated(originOf(monitor.outputName()) + QPointF(0.0, offsets[static_cast<std::size_t>(slot->row)]));
}

std::optional<WindowId> Engine::focusedWindow() const
{
    return d->focused;
}

std::optional<WindowId> Engine::movingWindow() const
{
    if (!d->windowDrag || !d->windowDrag->moving) {
        return std::nullopt;
    }
    return d->windowDrag->window;
}

}
