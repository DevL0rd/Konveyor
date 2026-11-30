#pragma once

#include "config/types.h"
#include "layout/overview/canvas.h"

#include <QLineF>
#include <QList>
#include <QRectF>
#include <QString>

#include <utility>

namespace Konveyor::Layout
{

struct MinimapLook
{
    double size = 0.2;
    double maxWidth = 0.3;
    Config::MinimapWorkspaces workspaces = Config::MinimapWorkspaces::Current;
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

struct MinimapRow
{
    QString output;
    int row = 0;
    int index = 0;
    QString name;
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
    QList<MinimapRow> rows;
    QList<QLineF> separators;

    QRectF toMini(const QRectF &world) const;
    QPointF toMini(const QPointF &world) const;
};

std::pair<int, int> minimapRows(const WorkspaceStack &stack, Config::MinimapWorkspaces workspaces);
MinimapLayout layoutMinimap(const QList<WorkspaceStack> &stacks, const QString &focusOutput, const MinimapLook &look);
QRectF morphRect(const QRectF &from, const QRectF &to, double t);
double morphProgress(double t);
double morphOpacity(double t);

}
