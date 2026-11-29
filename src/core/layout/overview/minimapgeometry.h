#pragma once

#include "layout/overview/canvas.h"

#include <QLineF>
#include <QList>
#include <QRectF>
#include <QString>

namespace Konveyor::Layout
{

struct MinimapLook
{
    double size = 0.2;
    double margin = 16;
};

struct MinimapWindow
{
    WindowId id = 0;
    QString output;
    int row = 0;
    QRectF world;
    QRectF mini;
};

struct MinimapLayout
{
    QString output;
    QRectF rect;
    QRectF frame;
    double scale = 1;
    QList<MinimapWindow> windows;
    QList<QLineF> separators;

    QRectF toMini(const QRectF &world) const;
    QPointF toMini(const QPointF &world) const;
};

MinimapLayout layoutMinimap(
    const QList<WorkspaceStack> &stacks, const QString &focusOutput, const ZoomLimits &limits, const MinimapLook &look);
QRectF morphRect(const QRectF &from, const QRectF &to, double t);
double morphProgress(double t);
double morphOpacity(double t);

}
