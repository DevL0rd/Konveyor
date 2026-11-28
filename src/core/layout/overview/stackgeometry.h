#pragma once

#include "layout/engine/engine.h"
#include "layout/overview/zoomtypes.h"

#include <QHash>
#include <QList>
#include <QPointF>
#include <QRectF>

#include <optional>
#include <vector>

namespace Konveyor::Layout
{

using WindowFrames = QHash<WindowId, QRectF>;

struct StackView
{
    QPointF viewCentre;
    QPointF camera;
    double zoom = 1;

    QPointF toGlobal(QPointF stack) const { return viewCentre + zoom * (stack - camera); }
    QPointF toStack(QPointF global) const { return camera + (global - viewCentre) / zoom; }
    QRectF toGlobal(const QRectF &stack) const { return QRectF(toGlobal(stack.topLeft()), stack.size() * zoom); }
};

struct StackMetrics
{
    QSizeF view;
    QPointF centre;
    double hg = 0;
    double stride = 0;
    int rows = 0;
};

struct PlacedWindow
{
    WindowId id = 0;
    WorkspaceId workspace = 0;
    int row = 0;
    QRectF live;
    QRectF painted;
    double scale = 1;
    QPointF offset;
    QRectF clip;
    bool visible = false;
};

struct PlacedCard
{
    WorkspaceId workspace = 0;
    int row = 0;
    QRectF rect;
    double radius = 0;
    double dim = 0;
    double outline = 0;
    bool isActive = false;
    bool isEmpty = true;
    bool visible = false;
};

struct StackResult
{
    QString output;
    StackView view;
    QList<PlacedCard> cards;
    QList<PlacedWindow> windows;
    QList<WindowId> unframed;

    std::optional<int> cardAt(QPointF global) const;
    int nearestRow(QPointF global) const;
};

StackMetrics stackMetrics(const WorkspaceStack &stack, double t, const OverviewLook &look);
double alignedRow(const WorkspaceStack &stack);
QPointF alignedCamera(const WorkspaceStack &stack);
QPointF alignedCameraAt(const WorkspaceStack &stack, int row);
QPointF restCamera(const WorkspaceStack &stack, const OverviewLook &look);
QPointF clampCamera(const WorkspaceStack &stack, const OverviewLook &look, QPointF camera);
StackView viewFor(const WorkspaceStack &stack, const ZoomFrame &frame);
StackResult computeStack(
    const WorkspaceStack &stack, const StackView &view, double t, const OverviewLook &look, const WindowFrames &frames);
std::vector<int> reorderShifts(int count, int from, int to);

}
