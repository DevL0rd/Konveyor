#pragma once

#include "anim/duration.h"
#include "config/types.h"
#include "input/gesturefilter.h"
#include "layout/engine/engine.h"
#include "overview/fullscreenclaim.h"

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

namespace Layout
{
class GestureRouter;
}

class OutputRegistry;
struct OverlayTarget;
class VisibilityHolds;
class ZoomController;
class WindowRegistry;

struct OverviewHost
{
    KWin::Effect &effect;
    Layout::GestureRouter &gestures;
    const WindowRegistry &windows;
    const OutputRegistry &outputs;
    std::function<const Layout::Engine &()> readEngine;
    std::function<Layout::Engine &()> changeEngine;
    std::function<const Config::Config &()> config;
    std::function<void()> scheduleFlush;
    std::function<void()> minimapClicked;
    std::function<bool(const KWin::KeyboardKeyEvent &)> togglesOverview;
    std::function<bool(QChar)> hintKeyTaken;
    std::function<std::optional<Config::Action>(const KWin::KeyboardKeyEvent &)> keyAction;
    FullscreenClaim claim {};
};

struct RowReorder
{
    QString output;
    int row = 0;
    int gap = 0;
    double y = 0;
    bool operator==(const RowReorder &) const = default;
};

struct OverviewHints
{
    QHash<Layout::WindowId, QString> windows;
    QString typed;
    bool operator==(const OverviewHints &) const = default;
};

struct WindowPaint
{
    const KWin::RenderTarget &renderTarget;
    const KWin::RenderViewport &viewport;
    KWin::EffectWindow *window;
    int mask;
    KWin::Region deviceRegion;
    KWin::WindowPaintData &data;
};

class OverviewPart
{
public:
    explicit OverviewPart(OverviewHost &host)
        : m_host(host)
    { }
    virtual ~OverviewPart() = default;
    OverviewPart(const OverviewPart &) = delete;
    OverviewPart &operator=(const OverviewPart &) = delete;

    virtual bool isActive() const { return false; }
    virtual void configChanged(const Config::Config &config) { Q_UNUSED(config) }
    virtual void flushed() { }
    virtual void windowRemoved(Layout::WindowId id) { Q_UNUSED(id) }
    virtual void outputRemoved(const QString &name) { Q_UNUSED(name) }
    virtual void screenLocked(bool locked) { Q_UNUSED(locked) }
    virtual void teardown(bool compositorQuitting) { Q_UNUSED(compositorQuitting) }
    virtual void holdStill(bool still) { Q_UNUSED(still) }

protected:
    OverviewHost &host() const { return m_host; }

private:
    OverviewHost &m_host;
};

class Renderer : public OverviewPart
{
public:
    using OverviewPart::OverviewPart;

    virtual void prePaintScreen(KWin::ScreenPrePaintData &data, Anim::Duration zoomTime)
    {
        Q_UNUSED(data)
        Q_UNUSED(zoomTime)
    }
    virtual void prePaintWindow(KWin::RenderView *view, KWin::EffectWindow *window, KWin::WindowPrePaintData &data)
    {
        Q_UNUSED(view)
        Q_UNUSED(window)
        Q_UNUSED(data)
    }
    virtual bool placeWindow(WindowPaint &paint)
    {
        Q_UNUSED(paint)
        return true;
    }
    virtual void windowPainted(KWin::EffectWindow *window, const OverlayTarget &target)
    {
        Q_UNUSED(window)
        Q_UNUSED(target)
    }
    virtual void paintOverlay(const OverlayTarget &target) { Q_UNUSED(target) }
    virtual void postPaintScreen() { }
    virtual VisibilityHolds *holds() { return nullptr; }
    virtual QString setTrace(bool on)
    {
        Q_UNUSED(on)
        return QStringLiteral("the zoom trace is not provided by the renderer yet");
    }
    virtual QJsonDocument trace() const { return {}; }
    virtual bool tracing() const { return false; }
    virtual void addFrameCpu(std::chrono::nanoseconds cpu) { Q_UNUSED(cpu) }
    virtual void setSelection(std::optional<Layout::WindowId> window) { Q_UNUSED(window) }
    virtual void setReorder(const std::optional<RowReorder> &reorder) { Q_UNUSED(reorder) }
    virtual void setHints(const std::optional<OverviewHints> &hints) { Q_UNUSED(hints) }
};

class OverviewInput : public OverviewPart
{
public:
    using OverviewPart::OverviewPart;

    virtual bool key(KWin::KeyboardKeyEvent *event)
    {
        Q_UNUSED(event)
        return false;
    }
    virtual bool axis(const KWin::PointerAxisEvent &event)
    {
        Q_UNUSED(event)
        return false;
    }
    virtual bool touchDown(qint32 id, const QPointF &position, qint64 timestampMs)
    {
        Q_UNUSED(id)
        Q_UNUSED(position)
        Q_UNUSED(timestampMs)
        return false;
    }
    virtual bool touchMotion(qint32 id, const QPointF &position, qint64 timestampMs)
    {
        Q_UNUSED(id)
        Q_UNUSED(position)
        Q_UNUSED(timestampMs)
        return false;
    }
    virtual bool touchUp(qint32 id, qint64 timestampMs)
    {
        Q_UNUSED(id)
        Q_UNUSED(timestampMs)
        return false;
    }
    virtual void touchCancel() { }
    virtual void prePaintScreen() { }
    virtual void select(Layout::WindowId id) { Q_UNUSED(id) }
    virtual std::optional<Layout::WindowId> selection() const { return std::nullopt; }
    virtual std::optional<RowReorder> reorder() const { return std::nullopt; }
    virtual std::optional<OverviewHints> hints() const { return std::nullopt; }
};

class Minimap : public OverviewPart
{
public:
    using OverviewPart::OverviewPart;

    virtual void prePaintScreen(KWin::ScreenPrePaintData &data, Anim::Duration zoomTime)
    {
        Q_UNUSED(data)
        Q_UNUSED(zoomTime)
    }
    virtual void paintOverlay(const OverlayTarget &target) { Q_UNUSED(target) }
    virtual void postPaintScreen() { }
    virtual void setHeld(bool held) = 0;
    virtual bool canShow() const = 0;
    virtual bool holdsForCopies(KWin::EffectWindow *window) const = 0;
};

class Transitions : public OverviewPart
{
public:
    using OverviewPart::OverviewPart;

    virtual void desktopSwitching() { }

    virtual void prePaintScreen(KWin::ScreenPrePaintData &data, Anim::Duration zoomTime)
    {
        Q_UNUSED(data)
        Q_UNUSED(zoomTime)
    }
};

class Magnifier : public OverviewPart
{
public:
    using OverviewPart::OverviewPart;

    virtual void prePaintScreen(KWin::ScreenPrePaintData &data, Anim::Duration zoomTime)
    {
        Q_UNUSED(data)
        Q_UNUSED(zoomTime)
    }
    virtual void postPaintScreen() { }
    virtual void requestOverview(Layout::OverviewRequest request) { Q_UNUSED(request) }
    virtual bool pinchBegin(int fingers)
    {
        Q_UNUSED(fingers)
        return false;
    }
    virtual bool pinchUpdate(double scale)
    {
        Q_UNUSED(scale)
        return false;
    }
    virtual bool pinchEnd() { return false; }
    virtual bool swipeBegin(int fingers)
    {
        Q_UNUSED(fingers)
        return false;
    }
    virtual bool swipeUpdate(const QPointF &delta, qint64 timestampMs)
    {
        Q_UNUSED(delta)
        Q_UNUSED(timestampMs)
        return false;
    }
    virtual bool swipeEnd() { return false; }
    virtual bool axis(const KWin::PointerAxisEvent *event)
    {
        Q_UNUSED(event)
        return false;
    }
    virtual QString setPaused(bool paused)
    {
        Q_UNUSED(paused)
        return QStringLiteral("zoom-pause is not provided by the zoom controller yet");
    }
};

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

    Renderer &renderer() { return *m_renderer; }
    OverviewInput &input() { return *m_input; }
    Minimap &minimap() { return *m_minimap; }
    Transitions &transitions() { return *m_transitions; }
    ZoomController &magnifier() { return *m_magnifier; }

private:
    template<typename Visitor> void forEachPart(Visitor &&visit) const;
    void paintOverlay(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport);
    void applyHoldStill();

    OverviewHost m_host;
    KWin::AnimationClock m_clock;
    Anim::Duration m_zoomTime {};
    std::unique_ptr<ZoomController> m_magnifier;
    std::unique_ptr<Renderer> m_renderer;
    std::unique_ptr<OverviewInput> m_input;
    std::unique_ptr<Minimap> m_minimap;
    std::unique_ptr<Transitions> m_transitions;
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
