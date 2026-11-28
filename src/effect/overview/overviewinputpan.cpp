#include "overview/overviewinput.h"

#include <input_event.h>

#include <cmath>

namespace Konveyor
{

namespace
{

constexpr double NotchUnits = 120.0;
constexpr double DeltaPerNotch = 15.0;

qint64 millisecondsOf(const KWin::PointerAxisEvent &event)
{
    return event.timestamp.count() / 1000;
}

}

bool OverviewInteraction::pointerAxis(const KWin::PointerAxisEvent &event)
{
    if (m_press) {
        return true;
    }
    const Qt::KeyboardModifiers modifiers = event.modifiersRelevantForGlobalShortcuts;
    if ((modifiers & ~Qt::KeyboardModifiers(Qt::ShiftModifier)).toInt() != 0) {
        return false;
    }
    return event.source == KWin::PointerAxisSource::Finger ? fingerPan(event) : wheelStep(event);
}

void OverviewInteraction::step(Axis axis, int direction)
{
    if (axis == Axis::Horizontal) {
        run(direction > 0 ? "focus-column-right" : "focus-column-left");
    } else {
        run(direction > 0 ? "focus-workspace-down" : "focus-workspace-up");
    }
}

void OverviewInteraction::activateCard(const StackPick &pick, int row)
{
    const Layout::StackWorkspace &workspace = pick.stack.workspaces.at(row);
    Layout::Engine &engine = host().changeEngine();
    if (workspace.isActive) {
        engine.focusOutput(pick.stack.output);
    } else {
        engine.focusWorkspace(pick.stack.output, workspace.index);
    }
}

bool OverviewInteraction::wheelStep(const KWin::PointerAxisEvent &event)
{
    const double units = event.deltaV120 != 0 ? event.deltaV120 : event.delta * (NotchUnits / DeltaPerNotch);
    if (units == 0.0) {
        return true;
    }
    const bool shifted = event.modifiersRelevantForGlobalShortcuts.testFlag(Qt::ShiftModifier);
    const Axis axis = event.orientation == Qt::Horizontal || shifted ? Axis::Horizontal : Axis::Vertical;
    double &accumulated = m_wheel[static_cast<int>(axis)];
    accumulated += units;
    if (std::abs(accumulated) < NotchUnits) {
        return true;
    }
    const std::optional<StackPick> pick = m_hits.pickAt(event.position);
    if (!pick) {
        return true;
    }
    if (axis == Axis::Horizontal) {
        activateCard(*pick, m_hits.rowAt(*pick, event.position));
    } else {
        host().changeEngine().focusOutput(pick->stack.output);
    }
    while (std::abs(accumulated) >= NotchUnits) {
        const int direction = accumulated > 0 ? 1 : -1;
        accumulated -= direction * NotchUnits;
        step(axis, direction);
    }
    return true;
}

double OverviewInteraction::swipeScale(Axis axis, const StackPick &pick) const
{
    if (axis == Axis::Horizontal) {
        return 1.0 / pick.result.view.zoom;
    }
    return pick.stack.heightWithGap * m_hits.rowsPerPixel(pick);
}

void OverviewInteraction::beginSwipe(Axis axis, const StackPick &pick, int row, double scale)
{
    endSwipe(axis);
    Layout::Engine &engine = host().changeEngine();
    if (axis == Axis::Horizontal) {
        activateCard(pick, row);
        engine.beginSwipe(pick.stack.output, false);
    } else {
        engine.beginWorkspaceSwipe(pick.stack.output, false);
    }
    m_swipes[static_cast<int>(axis)] = Swipe {scale};
}

void OverviewInteraction::feedSwipe(Axis axis, double delta, qint64 timestampMs)
{
    const std::optional<Swipe> &swipe = m_swipes[static_cast<int>(axis)];
    if (!swipe) {
        return;
    }
    Layout::Engine &engine = host().changeEngine();
    if (axis == Axis::Horizontal) {
        engine.updateSwipe(delta * swipe->perInput, timestampMs, false);
    } else {
        engine.updateWorkspaceSwipe(delta * swipe->perInput, timestampMs, false);
    }
}

void OverviewInteraction::endSwipe(Axis axis)
{
    std::optional<Swipe> &swipe = m_swipes[static_cast<int>(axis)];
    if (!swipe) {
        return;
    }
    swipe.reset();
    Layout::Engine &engine = host().changeEngine();
    if (axis == Axis::Horizontal) {
        engine.endSwipe(false);
    } else {
        engine.endWorkspaceSwipe(false);
    }
}

void OverviewInteraction::endSwipes()
{
    endSwipe(Axis::Horizontal);
    endSwipe(Axis::Vertical);
}

bool OverviewInteraction::fingerPan(const KWin::PointerAxisEvent &event)
{
    const Axis axis = event.orientation == Qt::Horizontal ? Axis::Horizontal : Axis::Vertical;
    if (event.delta == 0.0) {
        endSwipe(axis);
        return true;
    }
    if (!m_swipes[static_cast<int>(axis)]) {
        const std::optional<StackPick> pick = m_hits.pickAt(event.position);
        if (!pick) {
            return true;
        }
        beginSwipe(axis, *pick, m_hits.rowAt(*pick, event.position), swipeScale(axis, *pick));
    }
    feedSwipe(axis, event.delta, millisecondsOf(event));
    return true;
}

}
