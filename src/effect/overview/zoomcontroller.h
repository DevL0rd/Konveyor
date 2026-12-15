#pragma once

#include "anim/clock.h"
#include "input/zoomfilter.h"
#include "layout/gestures/gesturerouter.h"
#include "layout/overview/zoommodel.h"
#include "overview/kdeoverviewredirect.h"
#include "overview/magnifierbridge.h"
#include "overview/overviewpart.h"

#include <chrono>
#include <deque>
#include <functional>
#include <memory>
#include <optional>

namespace Konveyor
{

class ZoomController final : public OverviewPart, private Layout::ZoomSink
{
public:
    explicit ZoomController(OverviewHost &host);
    ~ZoomController() override;

    bool isActive() const;
    void configChanged(const Config::Config &config);
    void flushed();
    void outputRemoved(const QString &name);
    void screenLocked(bool locked);
    void teardown(bool compositorQuitting);

    void prePaintScreen(KWin::ScreenPrePaintData &data, Anim::Duration zoomTime);
    void postPaintScreen();
    void requestOverview(Layout::OverviewRequest request);
    bool swipeBegin(int fingers);
    bool swipeUpdate(const QPointF &delta, qint64 timestampMs);
    bool swipeEnd();
    bool axis(const KWin::PointerAxisEvent *event);
    QString setPaused(bool paused);
    QString pauseAfter(Anim::Duration delay);
    bool paused() const { return m_paused; }

    bool borderActivated(KWin::ElectricBorder border);
    void openOverviewOn(const Layout::ReturnWorkspace &target, std::optional<Layout::WindowId> window);
    void zoomInto(const Layout::ReturnWorkspace &target, std::optional<Layout::WindowId> window);
    void closeToReturn();
    void pan(const QString &output, const QPointF &delta);
    void releasePan();
    void follow(const QString &output, const QPointF &camera);
    void zoomStep(int direction, const Layout::ZoomFocus &focus);
    void setSelectionSink(std::function<void(Layout::WindowId)> sink) { m_selectionSink = std::move(sink); }
    bool overviewShown() const { return m_shown; }
    const Layout::ZoomModel &model() const { return m_model; }
    bool magnifierUsable() const { return m_bridge.isUsable(); }
    bool kdeOverviewKey(const QKeyCombination &combination) const { return m_redirect->togglesWith(combination); }

private:
    struct Command
    {
        enum class Kind
        {
            Begin,
            Pinch,
            Scroll,
            End,
            Wheel,
            Open,
            Close,
            Toggle,
            Pan,
            ReleasePan,
            Follow
        };

        Kind kind = Kind::End;
        double value = 0;
        Layout::ZoomDevice device = Layout::ZoomDevice::Wheel;
        Layout::ZoomFocus focus;
        QPointF vector;
        Anim::Duration inputTime {};
        std::optional<Layout::ReturnWorkspace> target;
        std::optional<Layout::WindowId> window;
    };

    bool zoomEnabled() const override { return m_enabled; }
    void zoomBegin(Layout::GestureDevice device, const QString &output, std::optional<QPointF> focus) override;
    void zoomUpdate(double scale, std::optional<QPointF> focus) override;
    void zoomEnd() override;

    void enqueue(const Command &command);
    void enqueueScroll(double amount);
    Layout::ZoomFocus focusAt(const QPointF &point, const QString &output = QString()) const;
    void settingsChanged(const Config::Config &config);
    void applySettings();
    Layout::KdeState kdeState();
    bool refusedNow() const;
    void advanceTime(Anim::Duration zoomTime);
    void watchKde(Anim::Duration now);
    void run(const Command &command, Anim::Duration now);
    void runGesture(const Command &command, Anim::Duration now);
    void runRequest(const Command &command, Anim::Duration now);
    bool focusRequest(const Command &command);
    void open(Anim::Duration now);
    void toggle(Anim::Duration now);
    void evaluate(Anim::Duration now);
    void sendMagnifierTargets();
    void updateShown();
    void land(const QList<Layout::WorkspaceStack> &stacks);
    void landOn(const Layout::ReturnWorkspace &target, const QList<Layout::WorkspaceStack> &stacks);
    void activatePendingWindow();
    void claim();
    void releaseClaim();
    void releaseClaimAtRest();
    void hardReset();
    bool reservesHotCorner(KWin::ElectricBorder border) const;
    bool settling() const;

    Anim::Duration m_raw {};
    Anim::Clock m_clock;
    Layout::ZoomModel m_model;
    Layout::ZoomSettings m_wanted;
    MagnifierBridge m_bridge;
    ZoomFilter m_filter;
    std::unique_ptr<KdeOverviewRedirect> m_redirect;
    std::deque<Command> m_commands;
    Anim::Duration m_framePeriod {};
    std::chrono::steady_clock::time_point m_paintStart;
    Anim::Duration m_paintTime {};
    Anim::Duration m_pausedTotal {};
    std::optional<Anim::Duration> m_pauseAnchor;
    std::optional<Anim::Duration> m_pauseDelay;
    std::optional<Anim::Duration> m_pauseAt;
    bool m_pauseDue = false;
    QString m_focusOutput;
    bool m_enabled = false;
    bool m_paused = false;
    bool m_direct = false;
    bool m_swipeZoom = false;
    bool m_shown = false;
    std::optional<Layout::WindowId> m_landWindow;
    std::function<void(Layout::WindowId)> m_selectionSink;
    bool m_reportedClaimTaken = false;
    bool m_kdeSent = false;
    bool m_pendingOpen = false;
    bool m_nextFrame = false;
    bool m_reportedNoMagnifier = false;
};

}
