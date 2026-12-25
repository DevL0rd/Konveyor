#pragma once

#include "layout/engine/engine.h"

#include <QJsonObject>
#include <QList>
#include <QString>

namespace Konveyor::Layout
{

struct SavedWindow
{
    QString appId;
    QString title;
    QString output;
    int workspaceIndex = 1;
    QString workspaceName;
    bool isFocused = false;
    RestorePlacement placement;
};

struct SavedLayout
{
    QList<SavedWindow> windows;
};

struct LayoutSession
{
    static SavedLayout capture(const Engine &engine);
    static void restore(Engine &engine, const SavedLayout &layout);
    static bool isRestoring(const Engine &engine);
    static bool addWindow(Engine &engine, WindowId id, const WindowProperties &properties, const QString &preferredOutput);
    static void windowRetitled(Engine &engine, WindowId id, const WindowProperties &properties);
};

QJsonObject placementToJson(const RestorePlacement &placement);
RestorePlacement placementFromJson(const QJsonObject &json);

QJsonObject savedLayoutToJson(const SavedLayout &layout);
SavedLayout savedLayoutFromJson(const QJsonObject &json);

}
