#pragma once

#include "anim/duration.h"
#include "layout/engine/engine.h"
#include "layout/overview/zoommodel.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointF>
#include <QRectF>
#include <QString>

#include <chrono>
#include <optional>

namespace Konveyor
{

std::chrono::nanoseconds threadCpuTime();

struct TracedCanvas
{
    int row = 0;
    QRectF screen;
    double lift = 1;
};

struct TracedPaint
{
    Layout::WindowId id = 0;
    QPointF scale;
    QPointF translation;
    QRectF frame;
    QRectF clip;
    std::optional<TracedCanvas> canvas;
};

class ZoomTrace
{
public:
    void setRecording(bool on);
    bool isRecording() const { return m_recording; }

    void beginFrame(const QString &view, Anim::Duration time, const Layout::ZoomState &state, bool kdeZoomActive, bool claimed);
    void paint(const TracedPaint &paint);
    void addCpu(std::chrono::nanoseconds cpu);
    QJsonDocument document() const;

private:
    bool m_recording = false;
    QJsonArray m_frames;
    QJsonArray m_paints;
    QJsonObject m_frame;
    std::chrono::nanoseconds m_cpu {};
    std::chrono::nanoseconds m_overhead {};
    bool m_open = false;

    void closeFrame();
    void insertCpu(QJsonObject &frame) const;
};

}
