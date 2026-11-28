#pragma once

#include "anim/clock.h"
#include "input/zoomfilter.h"
#include "layout/gestures/gesturerouter.h"
#include "layout/overview/zoommodel.h"
#include "overview/kdeoverviewredirect.h"
#include "overview/magnifierbridge.h"
#include "overview/overviewsystem.h"

#include <deque>
#include <memory>
#include <optional>

namespace Konveyor
{

class ZoomController final : public Magnifier, private Layout::ZoomSink
{
public:
    explicit ZoomController(OverviewHost &host);
    ~ZoomController() override;

    bool isActive() const override;
    void configChanged(const Config::Config &config) override;
    void flushed() override;
    void outputRemoved(const QString &name) override;
    void screenLocked(bool locked) override;
    void teardown(bool compositorQuitting) override;

    void prePaintScreen(KWin::ScreenPrePaintData &data, Anim::Duration zoomTime) override;
    void postPaintScreen() override;
    void requestOverview(Layout::OverviewRequest request) override;
    bool swipeBegin(int fingers) override;
    bool swipeUpdate(const QPointF &delta, qint64 timestampMs) override;
    bool swipeEnd() override;
    bool axis(const KWin::PointerAxisEvent *event) override;
    QString setPaused(bool paused) override;

    bool borderActivated(KWin::ElectricBorder border);
    void openOverviewOn(const Layout::ReturnWorkspace &target, std::optional<Layout::WindowId> window);
    void zoomInto(const Layout::ReturnWorkspace &target, std::optional<Layout::WindowId> window);
    void closeToReturn();
    const Layout::ZoomModel &model() const { return m_model; }
    bool magnifierUsable() const { return m_bridge.isUsable(); }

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
            Toggle
        };

        Kind kind = Kind::End;
        double value = 0;
        Layout::ZoomDevice device = Layout::ZoomDevice::Wheel;
        Layout::ZoomFocus focus;
        std::optional<Layout::ReturnWorkspace> target;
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
    void open(Anim::Duration now);
    void toggle(Anim::Duration now);
    void evaluate(Anim::Duration now);
    void sendMagnifierTargets();
    void activateReturn(const Layout::ReturnWorkspace &target, const QList<Layout::WorkspaceStack> &stacks);
    void syncEngine();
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
    Anim::Duration m_pausedTotal {};
    std::optional<Anim::Duration> m_pauseAnchor;
    QString m_focusOutput;
    bool m_enabled = false;
    bool m_paused = false;
    bool m_direct = false;
    bool m_swipeZoom = false;
    bool m_engineShown = false;
    bool m_reportedClaimTaken = false;
    bool m_kdeSent = false;
    bool m_pendingOpen = false;
    bool m_nextFrame = false;
    bool m_reportedNoMagnifier = false;
};

}
