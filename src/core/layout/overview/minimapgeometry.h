#pragma once

#include "layout/overview/stackgeometry.h"

namespace Konveyor::Layout
{

struct MinimapLook
{
    double size = 0.2;
    double margin = 16;
    double padding = 8;
    int visibleCards = 3;
};

struct MinimapLayout
{
    QString output;
    QRectF rect;
    QRectF content;
    StackView view;
};

MinimapLayout layoutMinimap(const WorkspaceStack &stack, const OverviewLook &look, const MinimapLook &minimap);
QRectF morphRect(const QRectF &from, const QRectF &to, double t);
double morphOpacity(double t);

}
