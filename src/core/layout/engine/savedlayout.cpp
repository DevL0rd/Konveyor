#include "layout/engine/savedlayout.h"

#include "layout/common/sizelimits.h"

#include <QJsonArray>

namespace Konveyor::Layout
{

namespace
{

QJsonArray rectToJson(const QRectF &rect)
{
    return {rect.x(), rect.y(), rect.width(), rect.height()};
}

QRectF rectFromJson(const QJsonArray &array)
{
    return {array.at(0).toDouble(), array.at(1).toDouble(), array.at(2).toDouble(), array.at(3).toDouble()};
}

ColumnWidth widthFromJson(const QJsonObject &json)
{
    const bool isProportion = json.value(QStringLiteral("proportion")).toBool();
    const double value = json.value(QStringLiteral("width")).toDouble();
    if (value > 0.0 && value <= (isProportion ? MaxProportion : MaxPixelSize)) {
        return {isProportion, value};
    }
    return {};
}

void readSavedFloating(const QJsonObject &json, RestorePlacement &placement)
{
    const QJsonArray size = json.value(QStringLiteral("saved-floating-size")).toArray();
    if (size.size() == 2) {
        placement.savedFloatingSize = QSize(size.at(0).toInt(), size.at(1).toInt());
    }
    const QJsonArray position = json.value(QStringLiteral("saved-floating-position")).toArray();
    if (position.size() == 2) {
        placement.savedFloatingPosition = QPointF(position.at(0).toDouble(), position.at(1).toDouble());
    }
}

std::size_t indexFromJson(const QJsonValue &value)
{
    return static_cast<std::size_t>(std::max<qint64>(value.toInteger(), 0));
}

}

QJsonObject placementToJson(const RestorePlacement &placement)
{
    return {
        {QStringLiteral("floating"), placement.isFloating},
        {QStringLiteral("covers-locked-output"), placement.coversLockedOutput},
        {QStringLiteral("returns-to-floating"), placement.returnsToFloating},
        {QStringLiteral("sizing-mode"), static_cast<int>(placement.requestedSizingMode)},
        {QStringLiteral("saved-floating-size"),
            placement.savedFloatingSize
                ? QJsonValue(QJsonArray {placement.savedFloatingSize->width(), placement.savedFloatingSize->height()})
                : QJsonValue()},
        {QStringLiteral("saved-floating-position"),
            placement.savedFloatingPosition
                ? QJsonValue(QJsonArray {placement.savedFloatingPosition->x(), placement.savedFloatingPosition->y()})
                : QJsonValue()},
        {QStringLiteral("frame"), rectToJson(placement.floatingFrame)},
        {QStringLiteral("column"), static_cast<qint64>(placement.columnIndex)},
        {QStringLiteral("tile"), placement.tileIndex ? QJsonValue(static_cast<qint64>(*placement.tileIndex)) : QJsonValue()},
        {QStringLiteral("proportion"), placement.width.isProportion},
        {QStringLiteral("width"), placement.width.value},
        {QStringLiteral("fills-width"), placement.fillsWidth},
        {QStringLiteral("column-display"), placement.columnDisplay ? QJsonValue(static_cast<int>(*placement.columnDisplay)) : QJsonValue()},
    };
}

RestorePlacement placementFromJson(const QJsonObject &json)
{
    RestorePlacement placement;
    placement.isFloating = json.value(QStringLiteral("floating")).toBool();
    placement.coversLockedOutput = json.value(QStringLiteral("covers-locked-output")).toBool();
    placement.returnsToFloating = json.value(QStringLiteral("returns-to-floating")).toBool();
    const int mode = json.value(QStringLiteral("sizing-mode")).toInt();
    if (mode >= static_cast<int>(WindowMode::Normal) && mode <= static_cast<int>(WindowMode::Fullscreen)) {
        placement.requestedSizingMode = static_cast<WindowMode>(mode);
    }
    readSavedFloating(json, placement);
    placement.floatingFrame = rectFromJson(json.value(QStringLiteral("frame")).toArray());
    placement.columnIndex = indexFromJson(json.value(QStringLiteral("column")));
    if (const QJsonValue tile = json.value(QStringLiteral("tile")); !tile.isNull() && !tile.isUndefined()) {
        placement.tileIndex = indexFromJson(tile);
    }
    placement.width = widthFromJson(json);
    placement.fillsWidth = json.value(QStringLiteral("fills-width")).toBool();
    const QJsonValue display = json.value(QStringLiteral("column-display"));
    if (display == static_cast<int>(Config::ColumnDisplay::Normal) || display == static_cast<int>(Config::ColumnDisplay::Tabbed)) {
        placement.columnDisplay = static_cast<Config::ColumnDisplay>(display.toInt());
    }
    return placement;
}

QJsonObject savedLayoutToJson(const SavedLayout &layout)
{
    QJsonArray windows;
    for (const SavedWindow &window : layout.windows) {
        QJsonObject json = placementToJson(window.placement);
        json[QStringLiteral("app-id")] = window.appId;
        json[QStringLiteral("title")] = window.title;
        json[QStringLiteral("output")] = window.output;
        json[QStringLiteral("workspace")] = window.workspaceIndex;
        json[QStringLiteral("workspace-name")] = window.workspaceName;
        json[QStringLiteral("focused")] = window.isFocused;
        windows.append(json);
    }
    return {{QStringLiteral("windows"), windows}};
}

SavedLayout savedLayoutFromJson(const QJsonObject &json)
{
    SavedLayout layout;
    const QJsonArray windows = json.value(QStringLiteral("windows")).toArray();
    for (const auto &value : windows) {
        const QJsonObject object = value.toObject();
        SavedWindow window;
        window.appId = object.value(QStringLiteral("app-id")).toString();
        if (window.appId.isEmpty()) {
            continue;
        }
        window.title = object.value(QStringLiteral("title")).toString();
        window.output = object.value(QStringLiteral("output")).toString();
        window.workspaceIndex = std::max(object.value(QStringLiteral("workspace")).toInt(1), 1);
        window.workspaceName = object.value(QStringLiteral("workspace-name")).toString();
        window.isFocused = object.value(QStringLiteral("focused")).toBool();
        window.placement = placementFromJson(object);
        layout.windows.append(window);
    }
    return layout;
}

}
