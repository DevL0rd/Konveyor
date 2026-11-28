#pragma once

#include "layout/gestures/gesturerouter.h"

#include <QList>
#include <QPointF>
#include <QString>

#include <optional>

struct ZoomRecorder : Konveyor::Layout::ZoomSink
{
    struct Begin
    {
        Konveyor::Layout::GestureDevice device;
        QString output;
        std::optional<QPointF> focus;
    };

    bool zoomEnabled() const override { return enabled; }

    void zoomBegin(Konveyor::Layout::GestureDevice device, const QString &output, std::optional<QPointF> focus) override
    {
        begins.append({device, output, focus});
        active = true;
    }

    void zoomUpdate(double scale, std::optional<QPointF> focus) override
    {
        scales.append(scale);
        lastFocus = focus;
    }

    void zoomEnd() override
    {
        ++ends;
        active = false;
    }

    QList<Begin> begins;
    QList<double> scales;
    std::optional<QPointF> lastFocus;
    int ends = 0;
    bool enabled = true;
    bool active = false;
};
