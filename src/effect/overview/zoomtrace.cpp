#include "overview/zoomtrace.h"

#include "config/log.h"

#include <QJsonObject>

#include <ctime>

namespace Konveyor
{

namespace
{

QJsonArray rectJson(const QRectF &rect)
{
    return QJsonArray {rect.x(), rect.y(), rect.width(), rect.height()};
}

QLatin1StringView phaseName(Layout::ZoomPhase phase)
{
    switch (phase) {
    case Layout::ZoomPhase::Rest:
        return QLatin1StringView("rest");
    case Layout::ZoomPhase::Direct:
        return QLatin1StringView("direct");
    case Layout::ZoomPhase::Settling:
        return QLatin1StringView("settling");
    case Layout::ZoomPhase::AwaitingKdeRest:
        return QLatin1StringView("awaiting-kde-rest");
    }
    Q_UNREACHABLE();
}

}

std::chrono::nanoseconds threadCpuTime()
{
    timespec now {};
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &now) != 0) {
        qCCritical(lcKonveyor) << "konveyor: the thread cpu clock is not readable, so the zoom trace's cpu_us is wrong";
    }
    return std::chrono::seconds(now.tv_sec) + std::chrono::nanoseconds(now.tv_nsec);
}

void ZoomTrace::setRecording(bool on)
{
    m_recording = on;
    if (on) {
        m_frames = {};
        m_paints = {};
        m_frame = {};
        m_cpu = {};
        m_overhead = {};
        m_open = false;
    } else {
        closeFrame();
    }
}

void ZoomTrace::beginFrame(const QString &view, Anim::Duration time, const Layout::ZoomState &state, bool kdeZoomActive, bool claimed)
{
    if (!m_recording) {
        return;
    }
    const std::chrono::nanoseconds start = threadCpuTime();
    closeFrame();
    m_frame = QJsonObject {
        {QStringLiteral("view"), view},
        {QStringLiteral("time_ms"), std::chrono::duration<double, std::milli>(time).count()},
        {QStringLiteral("u"), state.u},
        {QStringLiteral("z"), state.z},
        {QStringLiteral("t"), state.t},
        {QStringLiteral("phase"), phaseName(state.phase)},
        {QStringLiteral("kde_target"), state.kdeTarget},
        {QStringLiteral("kde_zoom_active"), kdeZoomActive},
        {QStringLiteral("claimed"), claimed},
    };
    m_open = true;
    m_overhead = threadCpuTime() - start;
}

void ZoomTrace::paint(const TracedPaint &paint)
{
    if (!m_recording || !m_open) {
        return;
    }
    const std::chrono::nanoseconds start = threadCpuTime();
    QJsonObject traced {
        {QStringLiteral("id"), static_cast<qint64>(paint.id)},
        {QStringLiteral("scale"), QJsonArray {paint.scale.x(), paint.scale.y()}},
        {QStringLiteral("translation"), QJsonArray {paint.translation.x(), paint.translation.y()}},
        {QStringLiteral("frame"), rectJson(paint.frame)},
        {QStringLiteral("clip"), rectJson(paint.clip)},
    };
    if (paint.canvas) {
        traced.insert(QStringLiteral("row"), paint.canvas->row);
        traced.insert(QStringLiteral("screen"), rectJson(paint.canvas->screen));
        traced.insert(QStringLiteral("lift"), paint.canvas->lift);
    }
    m_paints.append(traced);
    m_overhead += threadCpuTime() - start;
}

void ZoomTrace::addCpu(std::chrono::nanoseconds cpu)
{
    if (m_recording && m_open) {
        m_cpu += cpu;
    }
}

QJsonDocument ZoomTrace::document() const
{
    QJsonArray frames = m_frames;
    if (m_open) {
        QJsonObject frame = m_frame;
        frame.insert(QStringLiteral("windows"), m_paints);
        insertCpu(frame);
        frames.append(frame);
    }
    return QJsonDocument(QJsonObject {
        {QStringLiteral("recording"), m_recording},
        {QStringLiteral("frames"), frames},
    });
}

void ZoomTrace::closeFrame()
{
    if (!m_open) {
        return;
    }
    m_frame.insert(QStringLiteral("windows"), m_paints);
    insertCpu(m_frame);
    m_frames.append(m_frame);
    m_paints = {};
    m_frame = {};
    m_cpu = {};
    m_overhead = {};
    m_open = false;
}

void ZoomTrace::insertCpu(QJsonObject &frame) const
{
    using Micro = std::chrono::duration<double, std::micro>;
    frame.insert(QStringLiteral("cpu_us"), Micro(m_cpu - m_overhead).count());
    frame.insert(QStringLiteral("trace_us"), Micro(m_overhead).count());
}

}
