#pragma once

#include "anim/duration.h"
#include "config/types.h"
#include "input/gesturefilter.h"
#include "layout/engine/engine.h"
#include "overview/canvasrenderer.h"
#include "overview/fullscreenclaim.h"
#include "overview/minimap.h"
#include "overview/overviewinput.h"
#include "overview/overviewpart.h"
#include "overview/transitions.h"
#include "overview/zoomcontroller.h"

#include <effect/effect.h>
#include <effect/timeline.h>
#include <input_event.h>

#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointF>
#include <QString>

#include <chrono>
#include <functional>
#include <memory>
#include <optional>

namespace Konveyor
{

class OverviewSystem final : public GestureObserver
{
public:
    explicit OverviewSystem(OverviewHost host);
    ~OverviewSystem() override;

    Anim::Duration zoomTime() const { return m_zoomTime; }
    bool isActive() const;
    bool isShown() const;

    void prePaintScreen(KWin::ScreenPrePaintData &data);
    void postPaintScreen();
    void prePaintWindow(KWin::RenderView *view, KWin::EffectWindow *window, KWin::WindowPrePaintData &data);
    bool placeWindow(WindowPaint &paint);
    void beginScreen(const KWin::Region &deviceRegion);
    void windowPainted(KWin::EffectWindow *window, const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport);
    void endScreen(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport);

    void flushed();
    void configChanged(const Config::Config &config);
    void windowRemoved(Layout::WindowId id);
    void outputRemoved(const QString &name);
    void screenLocked(bool locked);
    void teardown(bool compositorQuitting);
    void setOnBattery(bool onBattery);

    void requestOverview(Layout::OverviewRequest request);
    bool borderActivated(KWin::ElectricBorder border);
    bool key(KWin::KeyboardKeyEvent *event);

    bool pinchBegin(int fingers) override;
    bool pinchUpdate(double scale) override;
    bool pinchEnd() override;
    bool swipeBegin(int fingers) override;
    bool swipeUpdate(const QPointF &delta, qint64 timestampMs) override;
    bool swipeEnd() override;
    bool axis(const KWin::PointerAxisEvent *event) override;
    bool touchDown(qint32 id, const QPointF &position, qint64 timestampMs) override;
    bool touchMotion(qint32 id, const QPointF &position, qint64 timestampMs) override;
    bool touchUp(qint32 id, qint64 timestampMs) override;
    void touchCancel() override;

    bool tracing() const { return m_renderer->tracing(); }
    void addFrameCpu(std::chrono::nanoseconds cpu) { m_renderer->addFrameCpu(cpu); }

    QJsonDocument status() const;
    QJsonDocument zoomTrace() const;
    QString debugAction(const QJsonObject &action);

    CanvasRenderer &renderer() { return *m_renderer; }
    OverviewInteraction &input() { return *m_input; }
    StackMinimap &minimap() { return *m_minimap; }
    WorkspaceTransitions &transitions() { return *m_transitions; }
    ZoomController &magnifier() { return *m_magnifier; }

private:
    void paintOverlay(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport);
    void applyHoldStill();

    OverviewHost m_host;
    KWin::AnimationClock m_clock;
    Anim::Duration m_zoomTime {};
    std::unique_ptr<ZoomController> m_magnifier;
    std::unique_ptr<CanvasRenderer> m_renderer;
    std::unique_ptr<OverviewInteraction> m_input;
    std::unique_ptr<StackMinimap> m_minimap;
    std::unique_ptr<WorkspaceTransitions> m_transitions;
    KWin::EffectWindow *m_lastWindow = nullptr;
    KWin::Region m_overlayRegion;
    bool m_overlayPainted = true;
    bool m_swipeSwallowed = false;
    bool m_reduceMotion = false;
    bool m_onBattery = false;
    bool m_still = false;
};

class CpuSpan
{
public:
    explicit CpuSpan(OverviewSystem &overview);
    ~CpuSpan() { end(); }
    CpuSpan(const CpuSpan &) = delete;
    CpuSpan &operator=(const CpuSpan &) = delete;

    void end();

private:
    OverviewSystem *m_overview;
    std::chrono::nanoseconds m_start {};
};

}
