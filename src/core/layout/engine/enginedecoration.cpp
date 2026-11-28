#include "layout/engine/enginedecoration.h"

#include <algorithm>
#include <cmath>

namespace Konveyor::Layout
{

namespace
{

bool drawsOnInactiveWindows(const Config::Border &ring)
{
    return ring.inactive.isSet() || (!ring.inactiveStyle.isEmpty() && ring.inactiveStyle != Config::kBorderStyleNone);
}

RingHandover handoverAt(const Monitor &monitor, std::size_t index, const Workspace &workspace)
{
    const Config::FocusRingTransition mode = monitor.options()->layout.focusRingTransition;
    if (mode == Config::FocusRingTransition::Ride || !monitor.isWorkspaceTransitioning()) {
        return {};
    }
    const double live = monitor.visibleWorkspacePosition();
    const auto here = static_cast<double>(index);
    const bool isTarget = index == monitor.activeWorkspaceIndex();
    if (mode == Config::FocusRingTransition::Crossfade) {
        const double weight = std::clamp(1.0 - std::abs(here - live), 0.0, 1.0);
        return {weight, isTarget || weight <= 0.0 ? std::nullopt : workspace.activeWindow()};
    }
    const auto target = static_cast<double>(monitor.activeWorkspaceIndex());
    const std::optional<std::size_t> previous = monitor.previousWorkspaceIndex();
    if (monitor.isWorkspaceGesture() || !previous || *previous == monitor.activeWorkspaceIndex()) {
        return {};
    }
    const auto origin = static_cast<double>(*previous);
    if (live < std::min(origin, target) || live > std::max(origin, target)) {
        return {};
    }
    if (index == *previous) {
        return {1.0, workspace.activeWindow()};
    }
    return {isTarget ? 0.0 : 1.0, std::nullopt};
}

}

ResolvedPaint paintFor(const Config::Border &border, bool urgent, bool active)
{
    const Config::Paint &paint = urgent ? border.urgent : (active ? border.active : border.inactive);
    return {paint.source, paint.color, paint.gradient};
}

DecorationState decorationFor(const Config::Border &border, bool enabled, bool urgent, bool active)
{
    DecorationState state;
    state.enabled = enabled && border.enabled;
    state.width = border.width;
    state.paint = paintFor(border, urgent, active);
    state.style = urgent ? border.urgentStyle : (active ? border.activeStyle : border.inactiveStyle);
    return state;
}

RingHandover ringHandoverFor(const Engine::Private &engine, const WorkspaceRenderContext &context, const Workspace &workspace)
{
    const auto monitor = engine.monitorIndexByName(context.output);
    return monitor ? handoverAt(engine.monitors[*monitor], static_cast<std::size_t>(context.index - 1), workspace) : RingHandover();
}

DecorationState focusRingFor(const Tile &tile, bool coversOutput, const RingHandover &ring)
{
    const LayoutWindow &window = tile.window();
    const bool active = window.isActivated() || ring.carrier == window.id();
    const bool shown = active || window.isUrgent() || drawsOnInactiveWindows(tile.focusRingConfig());
    DecorationState state = decorationFor(tile.focusRingConfig(), shown && !coversOutput, window.isUrgent(), active);
    state.opacity = ring.opacity;
    return state;
}

}
