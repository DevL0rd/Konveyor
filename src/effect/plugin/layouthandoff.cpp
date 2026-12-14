#include "plugin/layouthandoff.h"

#include "kwin/windowregistry.h"
#include "layout/workspace/workspace.h"

#include <window.h>
#include <workspace.h>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <tuple>

namespace Konveyor
{

namespace
{

constexpr const char *handoffProperty = "konveyorLayoutHandoff";

QJsonArray rectToJson(const QRectF &rect)
{
    return {rect.x(), rect.y(), rect.width(), rect.height()};
}

QRectF rectFromJson(const QJsonArray &array)
{
    return {array.at(0).toDouble(), array.at(1).toDouble(), array.at(2).toDouble(), array.at(3).toDouble()};
}

QJsonObject entryToJson(const QUuid &window, const QString &output, int workspaceIndex, const Layout::RestorePlacement &placement)
{
    return {
        {QStringLiteral("window"), window.toString()},
        {QStringLiteral("output"), output},
        {QStringLiteral("workspace"), workspaceIndex},
        {QStringLiteral("workspaceId"), static_cast<qint64>(placement.workspace)},
        {QStringLiteral("revivesWorkspace"), placement.revivesWorkspace},
        {QStringLiteral("floating"), placement.isFloating},
        {QStringLiteral("coversLockedOutput"), placement.coversLockedOutput},
        {QStringLiteral("returnsToFloating"), placement.returnsToFloating},
        {QStringLiteral("sizingMode"), static_cast<int>(placement.requestedSizingMode)},
        {QStringLiteral("savedFloatingSize"),
            placement.savedFloatingSize
                ? QJsonValue(QJsonArray {placement.savedFloatingSize->width(), placement.savedFloatingSize->height()})
                : QJsonValue()},
        {QStringLiteral("savedFloatingPosition"),
            placement.savedFloatingPosition
                ? QJsonValue(QJsonArray {placement.savedFloatingPosition->x(), placement.savedFloatingPosition->y()})
                : QJsonValue()},
        {QStringLiteral("frame"), rectToJson(placement.floatingFrame)},
        {QStringLiteral("column"), static_cast<qint64>(placement.columnIndex)},
        {QStringLiteral("tile"), placement.tileIndex ? QJsonValue(static_cast<qint64>(*placement.tileIndex)) : QJsonValue()},
        {QStringLiteral("proportion"), placement.width.isProportion},
        {QStringLiteral("width"), placement.width.value},
        {QStringLiteral("fillsWidth"), placement.fillsWidth},
        {QStringLiteral("columnDisplay"), placement.columnDisplay ? QJsonValue(static_cast<int>(*placement.columnDisplay)) : QJsonValue()},
    };
}

void readRevival(const QJsonObject &object, const QString &output, int workspaceIndex, QHash<qint64, Layout::WorkspaceId> &revivedIds,
    Layout::RestorePlacement &placement)
{
    if (!object.value(QStringLiteral("revivesWorkspace")).toBool()) {
        return;
    }
    const qint64 handedId = object.value(QStringLiteral("workspaceId")).toInteger();
    if (!revivedIds.contains(handedId)) {
        revivedIds.insert(handedId, Layout::Workspace::reserveId());
    }
    placement.revivesWorkspace = true;
    placement.workspace = revivedIds.value(handedId);
    placement.slot = Layout::WorkspaceSlot {output, static_cast<std::size_t>(workspaceIndex)};
}

void readSavedFloating(const QJsonObject &object, Layout::RestorePlacement &placement)
{
    const QJsonArray size = object.value(QStringLiteral("savedFloatingSize")).toArray();
    if (size.size() == 2) {
        placement.savedFloatingSize = QSize(size.at(0).toInt(), size.at(1).toInt());
    }
    const QJsonArray position = object.value(QStringLiteral("savedFloatingPosition")).toArray();
    if (position.size() == 2) {
        placement.savedFloatingPosition = QPointF(position.at(0).toDouble(), position.at(1).toDouble());
    }
}
}

void LayoutHandoff::give(
    const Layout::Engine &engine, const WindowRegistry &windows, const QHash<KWin::Window *, Layout::RestorePlacement> &hiddenPlacements)
{
    QJsonArray entries;
    const QList<Layout::WindowState> states = engine.windowStates();
    for (const Layout::WindowState &state : states) {
        const KWin::Window *window = windows.windowOf(state.id);
        const std::optional<Layout::RestorePlacement> placement = engine.placementOf(state.id);
        if (window && placement) {
            entries.append(entryToJson(window->internalId(), state.output, state.workspaceIndex, *placement));
        }
    }
    const QList<Layout::WorkspaceState> workspaces = engine.workspaceStates();
    for (auto hidden = hiddenPlacements.constBegin(); hidden != hiddenPlacements.constEnd(); ++hidden) {
        const auto workspace = std::ranges::find(workspaces, hidden->workspace, &Layout::WorkspaceState::id);
        if (workspace != workspaces.end()) {
            entries.append(entryToJson(hidden.key()->internalId(), workspace->output, workspace->index, *hidden));
        } else if (hidden->revivesWorkspace && hidden->slot) {
            entries.append(entryToJson(hidden.key()->internalId(), hidden->slot->output, static_cast<int>(hidden->slot->index), *hidden));
        }
    }
    KWin::workspace()->setProperty(handoffProperty, QJsonDocument(entries).toJson(QJsonDocument::Compact));
}

LayoutHandoff LayoutHandoff::take()
{
    const QByteArray json = KWin::workspace()->property(handoffProperty).toByteArray();
    KWin::workspace()->setProperty(handoffProperty, QVariant());
    LayoutHandoff handoff;
    const QJsonArray entries = QJsonDocument::fromJson(json).array();
    QHash<qint64, Layout::WorkspaceId> revivedIds;
    for (const auto &value : entries) {
        const QJsonObject object = value.toObject();
        Entry entry;
        entry.output = object.value(QStringLiteral("output")).toString();
        entry.workspaceIndex = object.value(QStringLiteral("workspace")).toInt();
        readRevival(object, entry.output, entry.workspaceIndex, revivedIds, entry.placement);
        entry.placement.isFloating = object.value(QStringLiteral("floating")).toBool();
        entry.placement.coversLockedOutput = object.value(QStringLiteral("coversLockedOutput")).toBool();
        entry.placement.returnsToFloating = object.value(QStringLiteral("returnsToFloating")).toBool();
        const int mode = object.value(QStringLiteral("sizingMode")).toInt();
        if (mode >= static_cast<int>(Layout::WindowMode::Normal) && mode <= static_cast<int>(Layout::WindowMode::Fullscreen)) {
            entry.placement.requestedSizingMode = static_cast<Layout::WindowMode>(mode);
        }
        readSavedFloating(object, entry.placement);
        entry.placement.floatingFrame = rectFromJson(object.value(QStringLiteral("frame")).toArray());
        entry.placement.columnIndex = static_cast<std::size_t>(object.value(QStringLiteral("column")).toInteger());
        if (const QJsonValue tile = object.value(QStringLiteral("tile")); !tile.isNull()) {
            entry.placement.tileIndex = static_cast<std::size_t>(tile.toInteger());
        }
        entry.placement.width = {object.value(QStringLiteral("proportion")).toBool(), object.value(QStringLiteral("width")).toDouble()};
        entry.placement.fillsWidth = object.value(QStringLiteral("fillsWidth")).toBool();
        const QJsonValue display = object.value(QStringLiteral("columnDisplay"));
        if (display == static_cast<int>(Config::ColumnDisplay::Normal) || display == static_cast<int>(Config::ColumnDisplay::Tabbed)) {
            entry.placement.columnDisplay = static_cast<Config::ColumnDisplay>(display.toInt());
        }
        handoff.m_entries.insert(QUuid::fromString(object.value(QStringLiteral("window")).toString()), entry);
    }
    return handoff;
}

bool LayoutHandoff::comesBefore(KWin::Window *first, KWin::Window *second) const
{
    const auto key = [this](KWin::Window *window) {
        const auto entry = m_entries.constFind(window->internalId());
        if (entry == m_entries.constEnd()) {
            return std::tuple(true, QString(), 0, false, std::size_t(0), std::size_t(0));
        }
        return std::tuple(false, entry->output, entry->workspaceIndex, entry->placement.isFloating, entry->placement.columnIndex,
            entry->placement.tileIndex.value_or(0));
    };
    return key(first) < key(second);
}

std::optional<HandedOverPlacement> LayoutHandoff::takePlacement(KWin::Window *window, const Layout::Engine &engine)
{
    if (!m_entries.contains(window->internalId())) {
        return std::nullopt;
    }
    const Entry handed = m_entries.take(window->internalId());
    if (handed.placement.revivesWorkspace) {
        return HandedOverPlacement {handed.output, handed.placement};
    }
    std::optional<Layout::WorkspaceState> target;
    const QList<Layout::WorkspaceState> workspaces = engine.workspaceStates();
    for (const Layout::WorkspaceState &workspace : workspaces) {
        if (workspace.output == handed.output && workspace.index <= handed.workspaceIndex && (!target || workspace.index > target->index)) {
            target = workspace;
        }
    }
    if (!target) {
        return std::nullopt;
    }
    Layout::RestorePlacement placement = handed.placement;
    placement.workspace = target->id;
    return HandedOverPlacement {handed.output, placement};
}

}
