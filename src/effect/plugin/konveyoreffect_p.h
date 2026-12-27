#pragma once

#include "plugin/konveyoreffect.h"

#include "dbus/dbusservice.h"
#include "decorations/accentcolor.h"
#include "decorations/cornercut.h"
#include "decorations/decorationlayer.h"
#include "decorations/fullscreenshade.h"
#include "input/gesturefilter.h"
#include "input/inputfilter.h"
#include "input/inputsignals.h"
#include "input/shortcutmanager.h"
#include "input/spillinputfilter.h"
#include "input/touchpadcontactreader.h"
#include "kwin/desktopsync.h"
#include "kwin/fullscreenguard.h"
#include "kwin/minimizerule.h"
#include "kwin/outputregistry.h"
#include "kwin/windowapplier.h"
#include "kwin/windowregistry.h"
#include "overview/overviewsystem.h"
#include "plasma/kontrolpanelstacking.h"
#include "plasma/plasmashellsync.h"
#include "plugin/configmanager.h"
#include "plugin/layouthandoff.h"
#include "plugin/notifications.h"
#include "plugin/statefile.h"
#include "plugin/windowmemorystore.h"

#include "anim/animation.h"
#include "anim/clock.h"
#include "config/loader.h"
#include "ipc/model.h"
#include "layout/common/desktoppeek.h"
#include "layout/common/edgehover.h"
#include "layout/gestures/gesturerouter.h"
#include "tools/widgettool.h"

#include <core/output.h>
#include <effect/effecthandler.h>
#include <input.h>
#include <options.h>
#include <wayland/seat.h>
#include <wayland_server.h>
#include <window.h>
#include <workspace.h>

#include <algorithm>
#include <chrono>
#include <utility>

#include <QDBusServiceWatcher>
#include <QDir>
#include <QJsonArray>
#include <QJsonObject>
#include <QPointer>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QTimer>

namespace Konveyor
{

inline constexpr int animationIntervalMs = 8;
inline constexpr int memorySaveDelayMs = 1000;
inline constexpr int layoutSaveDelayMs = 3000;
inline constexpr int interactivePhaseStart = 0;
inline constexpr int interactivePhaseStep = 1;
inline constexpr int interactivePhaseEnd = 2;

inline QString outputNameOf(KWin::Window *window)
{
    return window->output() ? window->output()->name() : QString();
}

inline QString outputNameAt(const QPointF &position)
{
    const KWin::LogicalOutput *output = KWin::workspace()->outputAt(position);
    return output ? output->name() : QString();
}

inline QList<std::pair<KWin::ElectricBorder, bool Config::HotCorners::*>> hotCornerFlags()
{
    return {
        {KWin::ElectricTopLeft, &Config::HotCorners::topLeft},
        {KWin::ElectricTopRight, &Config::HotCorners::topRight},
        {KWin::ElectricBottomLeft, &Config::HotCorners::bottomLeft},
        {KWin::ElectricBottomRight, &Config::HotCorners::bottomRight},
    };
}

inline bool cornerOn(const Config::HotCorners &corners, bool Config::HotCorners::*flag)
{
    return corners.enabled && corners.*flag;
}

inline const Config::HotCorners &hotCornersOn(const Config::Config &config, const QString &output)
{
    const auto entry = std::ranges::find_if(config.outputs, [&output](const Config::OutputConfig &candidate) {
        return candidate.hotCorners && candidate.name.compare(output, Qt::CaseInsensitive) == 0;
    });
    return entry == config.outputs.end() ? config.gestures.hotCorners : *entry->hotCorners;
}

void setDragFade(KWin::Window *window, std::optional<double> fade);

struct PeekedWindow
{
    QPointer<KWin::Window> window;
    bool keptVisible = false;
};

struct DesktopPeek
{
    QPointer<KWin::Window> kept;
    QString output;
    QList<PeekedWindow> faded;
    Layout::PeekAside aside;
    std::optional<QRectF> asideFrame;
    QPointF slideFrom;
    std::optional<Anim::Animation> fade;
    std::optional<Anim::Animation> slide;
    bool restoring = false;
};

struct HeldQuickTiling
{
    Layout::WindowId window = 0;
    bool tiling = false;
    bool maximize = false;
};

struct KonveyorEffect::Private
{
    Anim::Clock clock;
    ConfigManager config;
    AccentColor accent;
    WindowRegistry windows;
    FullscreenGuard fullscreenGuard;
    OutputRegistry outputs;
    Layout::Engine engine;
    Layout::GestureRouter gestures;
    WindowApplier applier;
    DecorationLayer decorations;
    CornerCut cornerCut;
    bool cornerCutBlocked = false;
    FullscreenShade fullscreenShade;
    DesktopSync desktops;
    ShortcutManager shortcuts;
    PlasmaShellSync plasmaShell;
    KontrolPanelStacking kontrolPanelStacking;
    std::unique_ptr<SpillInputFilter> spillInput;
    std::unique_ptr<InputFilter> input;
    std::unique_ptr<InputSignals> inputSignals;
    std::unique_ptr<AxisFilter> axisInput;
    std::unique_ptr<DragMotionFilter> dragMotion;
    std::unique_ptr<GestureFilter> gestureInput;
    std::unique_ptr<TouchpadContactReader> touchpadContacts;
    std::unique_ptr<DBusService> dbus;
    std::unique_ptr<OverviewSystem> overview;
    QList<Layout::WorkspaceState> announcedWorkspaces;
    QTimer flushTimer;
    QTimer animationTimer;
    QTimer memorySaveTimer;
    QTimer layoutSaveTimer;
    QTimer startupRulesTimer;
    QTimer pointerFocusTimer;
    QTimer edgeHoverTimer;
    Layout::EdgeHoverTracker edgeHover;
    QTimer metaHoldTimer;
    Layout::MetaHold metaHold;
    std::optional<DesktopPeek> peek;
    QPointer<KWin::Window> pointerFocusCandidate;
    WindowMemoryStore memoryStore;
    StateFile layoutFile {QStringLiteral("saved-layout.json")};
    QJsonObject savedLayout;
    QDBusServiceWatcher logoutWatcher;
    bool sessionEnding = false;
    bool restoresWindows = false;
    LayoutHandoff handoff;
    bool animating = false;
    QSet<KWin::ElectricBorder> reservedCorners;
    double dragOrigin = 0;
    QPointF resizeOrigin;
    bool resizeByTouch = false;
    quint64 bindCount = 0;
    QString lastBindKey;
    QString lastBindAction;
    std::optional<Layout::WindowId> focusRequest;
    QPointer<KWin::Window> followedWindow;
    bool followAfterClose = false;
    std::optional<Layout::WindowId> titlebarDrag;
    std::optional<Layout::WindowId> windowedMove;
    std::optional<Layout::WindowId> cancelledMove;
    std::optional<HeldQuickTiling> quickTiling;
    std::optional<std::pair<Layout::WindowId, double>> draggedOpacity;
    std::optional<Layout::WindowId> touchLift;
    QPointer<KWin::Window> touchMoveResize;
    std::optional<Layout::WindowId> touchMovePending;
    QHash<Layout::WindowId, QString> homeOutputs;
    QHash<KWin::Window *, Layout::RestorePlacement> hiddenPlacements;
    QHash<Layout::WindowId, QHash<int, QPointer<KWin::Window>>> monitorOverlays;
    QHash<Layout::WindowId, QHash<int, QPointer<KWin::Window>>> monitorPanels;
    QSet<Layout::WindowId> placingMonitorOverlays;
    QSet<Layout::WindowId> placingMonitorPanels;

    Private(Layout::Hooks hooks, ShortcutManager::Handler shortcutHandler)
        : fullscreenGuard(windows)
        , engine(clock, std::move(hooks))
        , gestures(engine)
        , applier(windows)
        , decorations(accent)
        , fullscreenShade(windows)
        , desktops(windows, outputs)
        , shortcuts(std::move(shortcutHandler))
    { }
};
}
