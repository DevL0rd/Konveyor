#pragma once

#include "anim/duration.h"
#include "config/types.h"
#include "layout/engine/windowmemory.h"
#include "layout/overview/overviewgeometry.h"
#include "layout/overview/overviewinput.h"

#include <QList>
#include <QPointF>
#include <QRectF>
#include <QSizeF>
#include <QString>
#include <QStringList>

#include <functional>
#include <memory>
#include <optional>

namespace Konveyor::Anim
{
class Clock;
}

namespace Konveyor::Layout
{

using WindowId = quint64;
using WorkspaceId = quint64;

struct WindowHit
{
    WindowId id = 0;
    bool onTab = false;
    bool operator==(const WindowHit &) const = default;
};

struct OutputInfo
{
    QString name;
    QString makeModelSerial;
    QRectF geometry;
    QRectF workArea;
    double scale = 1.0;
    bool operator==(const OutputInfo &) const = default;
};

struct WindowProperties
{
    QString appId;
    QString title;
    QSizeF minSize;
    QSizeF maxSize;
    std::optional<WindowId> parent;
    bool isUrgent = false;
    bool isDialog = false;
    bool isResizable = true;
    bool wantsFullscreen = false;
    bool wantsMaximized = false;
    bool onAllDesktops = false;
    QSizeF frameSize;
    bool operator==(const WindowProperties &) const = default;
};

enum class ActivationPolicy
{
    Smart,
    Focus,
    NoFocus
};

enum class WindowMode
{
    Normal,
    Maximized,
    Fullscreen
};

enum class ResizeEdge : quint8
{
    None = 0,
    Top = 1,
    Bottom = 2,
    Left = 4,
    Right = 8
};

struct ResolvedPaint
{
    Config::ColorSource source = Config::ColorSource::Explicit;
    QColor color;
    std::optional<Config::Gradient> gradient;
    bool isSet() const { return source != Config::ColorSource::Explicit || color.isValid() || gradient.has_value(); }
    bool operator==(const ResolvedPaint &) const = default;
};

struct DecorationState
{
    bool enabled = false;
    double width = 0;
    double opacity = 1.0;
    ResolvedPaint paint;
    QString style;
    bool operator==(const DecorationState &) const = default;
};

struct TabBarState
{
    bool visible = false;
    QRectF rect;
    QList<QRectF> tabRects;
    QList<Config::CornerRadius> tabRadii;
    QList<ResolvedPaint> tabPaints;
    bool operator==(const TabBarState &) const = default;
};

struct WindowState
{
    WindowId id = 0;
    QString output;
    WorkspaceId workspace = 0;
    int workspaceIndex = 0;
    QRectF targetFrame;
    QRectF renderFrame;
    double renderAlpha = 1.0;
    double ruleOpacity = 1.0;
    bool visible = true;
    bool onActiveWorkspace = true;
    bool isFloating = false;
    bool isForceResizable = false;
    bool isForceResizableByRule = false;
    bool isExpansionForceResizable = false;
    bool isActive = false;
    bool isFocused = false;
    bool isUrgent = false;
    bool onAllDesktops = false;
    bool wantsAllDesktops = false;
    WindowMode sizingMode = WindowMode::Normal;
    WindowMode requestedSizingMode = WindowMode::Normal;
    bool isWindowedFullscreen = false;
    int stackingIndex = 0;
    std::optional<QSizeF> requestedMinSize;
    std::optional<QSizeF> requestedMaxSize;
    DecorationState focusRing;
    // The ring this window wore while it owned the focus, so a transition can keep
    // painting it after the window has already handed the focus over.
    DecorationState activeFocusRing;
    DecorationState border;
    Config::EventEffects eventEffects;
    std::optional<Config::CornerRadius> cornerRadius;
    bool clipToGeometry = false;
    TabBarState tabBar;
    int columnIndex = 0;
    int tileIndex = 0;
    std::optional<int> widthPresetIndex;
    std::optional<int> nativeWidthSuccessorIndex;
    int widthPresetCount = 0;
    bool operator==(const WindowState &) const = default;
};

struct RestorePlacement
{
    WorkspaceId workspace = 0;
    bool isFloating = false;
    bool coversLockedOutput = false;
    bool returnsToFloating = false;
    WindowMode requestedSizingMode = WindowMode::Normal;
    std::optional<QSize> savedFloatingSize;
    std::optional<QPointF> savedFloatingPosition;
    std::size_t columnIndex = 0;
    std::optional<std::size_t> tileIndex;
    ColumnWidth width;
    bool fillsWidth = false;
    std::optional<Config::ColumnDisplay> columnDisplay;
    QRectF floatingFrame;
};

struct OutputViewState
{
    QString output;
    WorkspaceId workspace = 0;
    double offset = 0.0;
    double width = 0.0;
    std::size_t activeColumn = 0;
};

struct WorkspaceState
{
    WorkspaceId id = 0;
    int index = 0;
    QString name;
    QString output;
    bool isActive = false;
    bool isFocused = false;
    bool isUrgent = false;
    std::optional<WindowId> activeWindow;
    QList<QList<WindowId>> columns;
    QList<Config::ColumnDisplay> columnDisplays;
    Config::GroupAppWindows groupAppWindows = Config::GroupAppWindows::Beside;
    bool operator==(const WorkspaceState &) const = default;
};

struct OutputState
{
    QString name;
    double transitionProgress = 0;
    std::optional<QRectF> dropHint;
    ResolvedPaint dropHintPaint;
    QColor backgroundColor;
    bool operator==(const OutputState &) const = default;
};

struct OverviewWindow
{
    WindowId id = 0;
    int workspaceIndex = 0;
    QRectF rect;
    std::optional<QRectF> normalRect;
    bool selected = false;
    bool focused = false;
    bool operator==(const OverviewWindow &) const = default;
};

struct OverviewScrollAmount
{
    // Pixel delta from a touchpad, or the wheel's 120-based delta when set.
    double pixels = 0.0;
    qint32 v120 = 0;

    double units() const { return v120 != 0 ? static_cast<double>(v120) : pixels * 8.0; }
};

struct OverviewView
{
    QString output;
    QRectF outputGeometry;
    double scale = 1.0;
    // Output-local offset of the visible content window.
    QPointF camera;
    QRectF contentBounds;
    QList<QRectF> workspaceRects;
    QList<OverviewWindow> windows;
    int activeWorkspace = 0;
    QMarginsF reserved;
    QList<OverviewSide> offscreen;
    // Index of the card being reordered, or -1.
    int draggedWorkspace = -1;
    // Index of the card under the pointer while a drag is running, or -1.
    int dropWorkspace = -1;
    std::optional<WindowId> draggedWindow;
    std::optional<QRectF> dropHintRect;
    QList<int> workspaceIndices;
    bool operator==(const OverviewView &) const = default;
};

// How strongly a workspace's focused window shows its ring while the workspace
// sits `distance` workspaces away from the live visible position.
double workspaceRingOpacity(Config::FocusRingTransition mode, double distance);

struct ActionResult
{
    bool ok = true;
    QString error;
};

struct Hooks
{
    std::function<void(WindowId)> closeWindow;
    std::function<void(const QString &)> spawn;
    std::function<void(const QString &, const QStringList &)> runWidgetTool;
    std::function<void()> toggleOverview;
    std::function<void(bool)> setOverviewOpen;
    std::function<void(const QString &)> compositorAction;
    std::function<void(quint64)> focusTaskbarItem;
    std::function<void(WindowId)> focusWindow;
    std::function<void()> windowMemoryChanged;
};

class Engine
{
public:
    explicit Engine(Anim::Clock &clock, Hooks hooks = {});
    ~Engine();
    Engine(const Engine &) = delete;
    Engine &operator=(const Engine &) = delete;

    void setConfig(const Config::Config &config);
    void setNativeDesktopPresentation(bool enabled);

    void addOutput(const OutputInfo &output);
    void updateOutput(const OutputInfo &output);
    void removeOutput(const QString &name);
    void focusOutput(const QString &name);
    std::optional<QString> focusedOutput() const;

    void addWindow(WindowId id, const WindowProperties &properties, const QString &preferredOutput, ActivationPolicy policy,
        const std::optional<RestorePlacement> &restore = std::nullopt);
    std::optional<RestorePlacement> placementOf(WindowId id) const;
    void removeWindow(WindowId id);
    void updateWindowProperties(WindowId id, const WindowProperties &properties);
    void windowSizeCommitted(WindowId id, const QSizeF &frameSize);
    void setWindowNativeSize(WindowId id, const QSizeF &frameSize);
    void setFloatingFrame(WindowId id, const QRectF &frame);
    void moveFloatingWindowToOutput(WindowId id, const QString &output);
    void activateWindow(WindowId id);
    void setLayoutFocused(bool focused);
    void setWindowFullscreen(WindowId id, bool fullscreen);
    void toggleWindowFillWidth(WindowId id);
    void setWindowUrgent(WindowId id, bool urgent);
    bool hasWindow(WindowId id) const;
    bool wantsWindow(const WindowProperties &properties) const;

    ActionResult perform(const Config::Action &action, std::optional<WindowId> target = {});
    void runWidgetTool(const QString &name, const QStringList &arguments) const;

    void beginSwipe(const QString &output, bool isTouchpad);
    void updateSwipe(double delta, qint64 timestampMs, bool isTouchpad);
    void endSwipe(std::optional<bool> isTouchpad, std::optional<WindowId> keepActive = std::nullopt);
    void beginWorkspaceSwipe(const QString &output, bool isTouchpad);
    void updateWorkspaceSwipe(double delta, qint64 timestampMs, bool isTouchpad);
    void endWorkspaceSwipe(std::optional<bool> isTouchpad);

    bool beginWindowDrag(WindowId id, const QPointF &pointer);
    void updateWindowDrag(const QPointF &pointer, const QString &output);
    bool toggleWindowDragFloating();
    void endWindowDrag();
    void cancelWindowDrag();
    bool beginResize(WindowId id, quint8 edges);
    void updateResize(const QPointF &delta);
    void endResize();
    void beginDataDrag();
    void dataDragEdgeScroll(const QString &output, const QPointF &pointer, qint64 timestampMs);
    void endDataDrag();

    void tickAnimations();
    bool isAnimating() const;

    QList<WindowState> windowStates() const;
    std::optional<WindowState> windowState(WindowId id) const;
    QList<WorkspaceState> workspaceStates() const;
    QList<OutputViewState> outputViewStates() const;
    QList<OutputState> outputStates() const;
    std::optional<WindowId> focusedWindow() const;
    std::optional<WindowId> movingWindow() const;
    std::optional<WindowId> windowAt(const QPointF &globalPos) const;
    std::optional<WindowHit> hitAt(const QPointF &globalPos) const;

    void focusWorkspace(const QString &output, int index);
    void setWindowMemory(const WindowMemory &memory);
    const WindowMemory &windowMemory() const;
    bool isWorkspaceTransitioning() const;
    bool isWorkspaceTransitioning(const QString &output) const;
    bool isOverviewOpen() const;
    bool isOverviewEnabled() const;
    double overviewProgress() const;
    QList<OverviewView> overviewViews() const;
    std::optional<OverviewView> overviewView(const QString &output) const;
    void setOverviewReserved(const QString &output, const QMarginsF &reserved);
    void overviewPan(const QString &output, const QPointF &delta);
    void overviewScroll(const QString &output, Qt::Orientation orientation, const OverviewScrollAmount &amount, bool shift,
        bool finger = false, std::optional<QPointF> pointer = std::nullopt);
    void overviewNavigate(OverviewDirection direction);
    std::optional<WindowId> overviewSelectedWindow() const;
    void overviewSelectWindow(std::optional<WindowId> id);
    bool overviewActivateSelected();
    void overviewMoveSelection(OverviewDirection direction);
    void overviewCycleSelection(bool forward);
    void overviewBeginWindowDrag(WindowId id, const QString &output, const QPointF &globalPos);
    void overviewBeginWorkspaceDrag(const QString &output, int workspaceIndex);
    void overviewUpdateDrag(const QPointF &globalPos);
    void overviewEndDrag();
    void overviewCancelDrag();
    // Pointer gestures inside the built-in overview. Press picks the window or
    // workspace under the pointer, move starts a drag once the pointer travels
    // far enough, and release either activates or finishes the drag.
    void overviewPointerPressed(const QPointF &globalPos);
    bool overviewPointerMoved(const QPointF &globalPos);
    bool overviewHover(const QPointF &globalPos);
    void overviewPointerReleased();
    bool overviewPointerActive() const;
    Anim::Duration timeUntilStartupEnds() const;
    void refreshRules();
    void setOverviewOpen(bool open);

    struct Private;

private:
    friend struct ConsistencyCheck;

    std::unique_ptr<Private> d;
};

}
