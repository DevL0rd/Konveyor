#include "layout/engine/engineprivate.h"

#include "config/log.h"

#include <QSet>

#include <algorithm>

namespace Konveyor::Layout
{

namespace
{

bool onSameWorkspace(const SavedWindow &first, const SavedWindow &second)
{
    return first.output == second.output && first.workspaceIndex == second.workspaceIndex;
}

struct MovedWindow
{
    WindowId id = 0;
    WindowProperties properties;
    QString output;
    const RestoreSlot *slot = nullptr;
};

struct FreeWorkspaces
{
    std::size_t begin = 0;
    std::size_t end = 0;
    QSet<WorkspaceId> taken;
};

FreeWorkspaces freeWorkspaces(const Monitor &monitor, const RestoredWorkspaces &restored, const SavedWindow &saved)
{
    FreeWorkspaces free {0, monitor.workspaces().size(), {}};
    for (auto other = restored.constBegin(); other != restored.constEnd(); ++other) {
        free.taken.insert(other.value());
        const auto index = monitor.indexOfWorkspace(other.value());
        if (!index || other.key().first != saved.output) {
            continue;
        }
        if (other.key().second < saved.workspaceIndex) {
            free.begin = std::max(free.begin, *index + 1);
        } else {
            free.end = std::min(free.end, *index);
        }
    }
    return free;
}

std::optional<std::size_t> nearestFreeWorkspace(const std::vector<Workspace> &workspaces, const FreeWorkspaces &free, std::size_t wanted)
{
    const auto distance = [wanted](std::size_t index) { return index > wanted ? index - wanted : wanted - index; };
    std::optional<std::size_t> nearest;
    for (std::size_t idx = free.begin; idx < free.end; ++idx) {
        if (free.taken.contains(workspaces[idx].id()) || !workspaces[idx].name().isEmpty()) {
            continue;
        }
        if (!nearest || distance(idx) < distance(*nearest)) {
            nearest = idx;
        }
    }
    return nearest;
}

void saveTile(SavedLayout &layout, const Engine &engine, const Tile &tile, SavedWindow place)
{
    const WindowProperties &properties = tile.window().properties();
    if (properties.appId.isEmpty() || properties.parent || properties.isDialog) {
        return;
    }
    place.appId = properties.appId;
    place.title = properties.title;
    place.placement = *engine.placementOf(tile.id());
    layout.windows.append(place);
}

}

bool Engine::Private::isRestoring() const
{
    return !restoreSlots.isEmpty() && atStartup();
}

const RestoreSlot *Engine::Private::restoreSlotOf(WindowId id) const
{
    if (!isRestoring()) {
        return nullptr;
    }
    const auto slot = std::ranges::find(restoreSlots, std::optional(id), &RestoreSlot::window);
    return slot == restoreSlots.end() ? nullptr : &*slot;
}

RestoreSlot *Engine::Private::freeRestoreSlot(const WindowProperties &properties)
{
    RestoreSlot *first = nullptr;
    for (RestoreSlot &slot : restoreSlots) {
        if (slot.window || slot.saved.appId != properties.appId) {
            continue;
        }
        if (slot.saved.title == properties.title) {
            return &slot;
        }
        if (!first) {
            first = &slot;
        }
    }
    return first;
}

RestoreSlot *Engine::Private::betterRestoreSlot(const RestoreSlot &current, const WindowProperties &properties)
{
    for (RestoreSlot &slot : restoreSlots) {
        if (&slot == &current || slot.saved.appId != properties.appId || slot.saved.title != properties.title) {
            continue;
        }
        const Tile *holder = slot.window ? tileOf(*slot.window) : nullptr;
        if (!holder || holder->window().properties().title != slot.saved.title) {
            return &slot;
        }
    }
    return nullptr;
}

WorkspaceId Engine::Private::restoreWorkspace(Monitor &monitor, const SavedWindow &saved)
{
    const std::vector<Workspace> &workspaces = monitor.workspaces();
    if (const auto named = saved.workspaceName.isEmpty() ? std::nullopt : monitor.workspaceNamed(saved.workspaceName)) {
        return workspaces[*named].id();
    }
    const std::pair<QString, int> key {saved.output, saved.workspaceIndex};
    if (const auto known = restoredWorkspaces.constFind(key); known != restoredWorkspaces.constEnd() && monitor.indexOfWorkspace(*known)) {
        return *known;
    }

    const FreeWorkspaces free = freeWorkspaces(monitor, restoredWorkspaces, saved);
    const std::size_t wanted = static_cast<std::size_t>(saved.workspaceIndex - 1);
    const std::optional<std::size_t> chosen = nearestFreeWorkspace(workspaces, free, wanted);
    WorkspaceId id = chosen ? workspaces[*chosen].id() : Workspace::reserveId();
    if (!chosen && !monitor.reviveWorkspace(id, free.end)) {
        id = workspaces[std::min(wanted, workspaces.size() - 1)].id();
    }
    restoredWorkspaces.insert(key, id);
    return id;
}

const RestoreSlot *Engine::Private::restoredNeighbour(const Tile &tile, const RestoreSlot &slot) const
{
    const RestoreSlot *other = restoreSlotOf(tile.id());
    return other && other != &slot && onSameWorkspace(other->saved, slot.saved) ? other : nullptr;
}

void Engine::Private::restoreColumn(RestorePlacement &placement, const Workspace &workspace, const RestoreSlot &slot) const
{
    const std::vector<Column> &columns = workspace.scrolling().columns();
    const std::size_t savedColumn = slot.saved.placement.columnIndex;
    const auto neighbour = [&](const Tile &tile) { return restoredNeighbour(tile, slot); };
    std::optional<std::size_t> after;
    std::optional<std::size_t> before;
    for (std::size_t idx = 0; idx < columns.size(); ++idx) {
        const std::vector<Tile> &tiles = columns[idx].tiles;
        const auto restored = std::ranges::find_if(tiles, [&](const Tile &tile) { return neighbour(tile) != nullptr; });
        if (restored == tiles.end()) {
            continue;
        }
        const std::size_t otherColumn = neighbour(*restored)->saved.placement.columnIndex;
        if (otherColumn == savedColumn && placement.tileIndex) {
            placement.columnIndex = idx;
            placement.tileIndex = static_cast<std::size_t>(std::ranges::count_if(tiles, [&](const Tile &tile) {
                const RestoreSlot *other = neighbour(tile);
                return other && other->saved.placement.tileIndex.value_or(0) < *slot.saved.placement.tileIndex;
            }));
            return;
        }
        if (otherColumn < savedColumn) {
            after = idx + 1;
        } else if (!before) {
            before = idx;
        }
    }
    placement.tileIndex.reset();
    placement.columnIndex = after ? *after : before ? *before : std::min(savedColumn, columns.size());
}

RestorePlacement Engine::Private::restorePlacement(const RestoreSlot &slot, const QString &preferredOutput, QString &output)
{
    Monitor *monitor = monitorByName(slot.saved.output);
    if (!monitor) {
        monitor = monitorByName(preferredOutput);
    }
    if (!monitor) {
        monitor = &monitors[activeMonitorIndex];
    }
    output = monitor->outputName();
    RestorePlacement placement = slot.saved.placement;
    placement.slot.reset();
    placement.revivesWorkspace = false;
    placement.workspace = restoreWorkspace(*monitor, slot.saved);
    if (!placement.isFloating) {
        restoreColumn(placement, *workspaceById(placement.workspace), slot);
    }
    return placement;
}

SavedLayout LayoutSession::capture(const Engine &engine)
{
    SavedLayout layout;
    for (const Monitor &monitor : engine.d->monitors) {
        const std::vector<Workspace> &workspaces = monitor.workspaces();
        for (std::size_t idx = 0; idx < workspaces.size(); ++idx) {
            const Workspace &workspace = workspaces[idx];
            const auto save = [&](const Tile &tile) {
                saveTile(layout, engine, tile,
                    {{}, {}, monitor.outputName(), static_cast<int>(idx) + 1, workspace.name(), engine.d->focused == tile.id(), {}});
            };
            for (const Column &column : workspace.scrolling().columns()) {
                std::ranges::for_each(column.tiles, save);
            }
            std::ranges::for_each(workspace.floating().tiles(), save);
        }
    }
    return layout;
}

void LayoutSession::restore(Engine &engine, const SavedLayout &layout)
{
    engine.d->restoreSlots.clear();
    engine.d->restoredWorkspaces.clear();
    for (const SavedWindow &window : layout.windows) {
        engine.d->restoreSlots.append({window, std::nullopt});
    }
    qCInfo(lcKonveyor) << "konveyor: restoring the places of" << layout.windows.size() << "windows as they open";
}

bool LayoutSession::isRestoring(const Engine &engine)
{
    return engine.d->isRestoring() && std::ranges::any_of(engine.d->restoreSlots, [](const RestoreSlot &slot) { return !slot.window; });
}

bool LayoutSession::addWindow(Engine &engine, WindowId id, const WindowProperties &properties, const QString &preferredOutput)
{
    if (!engine.d->isRestoring() || engine.d->monitors.empty() || properties.parent || properties.isDialog) {
        return false;
    }
    RestoreSlot *slot = engine.d->freeRestoreSlot(properties);
    if (!slot) {
        return false;
    }
    slot->window = id;
    QString output;
    const RestorePlacement placement = engine.d->restorePlacement(*slot, preferredOutput, output);
    qCInfo(lcKonveyor) << "konveyor: window" << id << properties.appId << "returns to workspace" << slot->saved.workspaceIndex << "on"
                       << output;
    engine.addWindow(id, properties, output, ActivationPolicy::NoFocus, placement);
    const auto focused = std::ranges::find_if(engine.d->restoreSlots,
        [&engine](const RestoreSlot &other) { return other.saved.isFocused && other.window && engine.hasWindow(*other.window); });
    if (focused != engine.d->restoreSlots.end()) {
        engine.focusWindow(*focused->window);
    }
    return true;
}

void LayoutSession::windowRetitled(Engine &engine, WindowId id, const WindowProperties &properties)
{
    const RestoreSlot *current = engine.d->restoreSlotOf(id);
    if (!current || current->saved.title == properties.title || engine.d->monitors.empty()) {
        return;
    }
    RestoreSlot *better = engine.d->betterRestoreSlot(*current, properties);
    if (!better) {
        return;
    }
    RestoreSlot *mine = &engine.d->restoreSlots[current - engine.d->restoreSlots.constData()];
    const auto outputOf = [&engine](WindowId window) {
        const Monitor *monitor = engine.d->monitorOf(window);
        return monitor ? monitor->outputName() : QString();
    };
    const std::optional<WindowId> focusedBefore = engine.d->focused;
    const std::optional<WindowId> holder = better->window && engine.hasWindow(*better->window) ? better->window : std::nullopt;
    QList<MovedWindow> moved {{id, properties, outputOf(id), better}};
    if (holder) {
        moved.append({*holder, engine.d->tileOf(*holder)->window().properties(), outputOf(*holder), mine});
    }
    qCInfo(lcKonveyor) << "konveyor: window" << id << properties.appId << "is the one saved on workspace" << better->saved.workspaceIndex
                       << "by its title; moving it there";
    better->window = id;
    mine->window = holder;
    for (const MovedWindow &window : std::as_const(moved)) {
        engine.removeWindow(window.id);
    }
    for (const MovedWindow &window : std::as_const(moved)) {
        QString output;
        const RestorePlacement placement = engine.d->restorePlacement(*window.slot, window.output, output);
        engine.addWindow(window.id, window.properties, output, ActivationPolicy::NoFocus, placement);
    }
    if (focusedBefore && engine.hasWindow(*focusedBefore)) {
        engine.focusWindow(*focusedBefore);
    }
}

}
