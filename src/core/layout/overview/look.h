#pragma once

#include "layout/overview/canvas.h"

#include <QMarginsF>
#include <QPointF>
#include <QRectF>
#include <QSizeF>

namespace Konveyor::Layout
{

struct LookRamps
{
    double backdrop = 0;
    double windows = 0;
    double labels = 0;
    double ambient = 0;
    double depth = 0;
};

struct WallpaperShift
{
    double scale = 1;
    QPointF offset;
};

LookRamps lookRamps(double t, double u, const ZoomLimits &limits);
double viewRow(const WorkspaceStack &stack, const CanvasView &view);
double rowRecede(double row, double viewRow, double reach);
QPointF wallpaperPan(const WorkspaceStack &stack, const CanvasView &view);
WallpaperShift parallaxShift(QPointF pan, QSizeF output, double amount, double ramp);
QRectF liftedRect(const QRectF &screen, double lift);
QMarginsF overflow(const WorkspaceStack &stack, const CanvasView &view);
double cascadeDelay(QPointF centre, QPointF origin, double furthest, double spread);
double cascadeOffsetWeight(double s, double delay, double spread);

}
