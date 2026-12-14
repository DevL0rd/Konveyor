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
    OverviewPart(const OverviewPart &) = delete;
    OverviewPart &operator=(const OverviewPart &) = delete;

protected:
    ~OverviewPart() = default;
    OverviewHost &host() const { return m_host; }

private:
    OverviewHost &m_host;
};

}
