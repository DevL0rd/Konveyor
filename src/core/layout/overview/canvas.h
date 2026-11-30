#pragma once

#include "layout/engine/engine.h"

#include <QHash>
#include <QList>
#include <QPointF>
#include <QRectF>
#include <QString>

#include <optional>

namespace Konveyor::Layout
{

enum class EdgeSide
{
    Left,
    Right,
    Top,
    Bottom
};

enum class Direction
{
    Left,
    Right,
    Up,
    Down
};

struct CanvasView
{
    QPointF centre;
    QPointF camera;
    double zoom = 1;
    bool operator==(const CanvasView &) const = default;
};

struct ZoomLimits
{
    double overview = 1;
    double fit = 1;
    double floor = 1;
};

struct CanvasWindow
{
    WindowId id = 0;
    int row = 0;
    QRectF canvas;
    QRectF screen;
    bool visible = false;
};

struct CanvasFrame
{
    QString output;
    CanvasView view;
    double t = 0;
    QList<CanvasWindow> windows;
    QList<EdgeSide> offscreen;
};

QHash<QString, WindowId> focusedWindows(const QList<WorkspaceState> &workspaces);
CanvasView canvasView(const WorkspaceStack &stack, const QPointF &camera, double zoom);
QPointF toScreen(const WorkspaceStack &stack, const CanvasView &view, QPointF canvas);
QPointF toCanvas(const WorkspaceStack &stack, const CanvasView &view, QPointF screen);
QRectF toScreen(const WorkspaceStack &stack, const CanvasView &view, const QRectF &canvas);

double rowStride(const WorkspaceStack &stack);
QRectF canvasRect(const WorkspaceStack &stack, int row, const QRectF &frame);
QPointF alignedCamera(const WorkspaceStack &stack, double row);
QRectF contentBounds(const WorkspaceStack &stack);
double fitZoom(const WorkspaceStack &stack);
ZoomLimits zoomLimits(const QList<WorkspaceStack> &stacks, const QString &focusOutput);
QPointF restCamera(const WorkspaceStack &stack, double zoom, std::optional<WindowId> focused);
QPointF fitCamera(const WorkspaceStack &stack, double zoom);
QPointF boundCamera(const WorkspaceStack &stack, const CanvasView &view, double rubber);
QPointF boundCameraFrom(const WorkspaceStack &stack, const CanvasView &view, double rubber, QPointF from);
QPointF containCamera(const WorkspaceStack &stack, const CanvasView &view);
CanvasFrame placeCanvas(const WorkspaceStack &stack, const CanvasView &view, double t, int stickyRow);
std::optional<WindowId> windowAt(const CanvasFrame &frame, QPointF global);
int rowAt(const WorkspaceStack &stack, const CanvasView &view, QPointF global);
double separatorY(const WorkspaceStack &stack, int row);
int gapAt(const WorkspaceStack &stack, const CanvasView &view, QPointF global);
int reorderedRow(int row, int gap);
std::optional<WindowId> neighbour(const CanvasFrame &frame, WindowId from, Direction direction);
QPointF revealCamera(const WorkspaceStack &stack, const CanvasView &view, const QRectF &canvas, double margin);

}
