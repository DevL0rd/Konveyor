#pragma once

#include "anim/duration.h"
#include "config/types.h"
#include "layout/engine/windowmemory.h"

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
    ResolvedPaint paint;
    QString style;
    double opacity = 1.0;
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
    bool isRestored = false;
    WindowMode sizingMode = WindowMode::Normal;
    WindowMode requestedSizingMode = WindowMode::Normal;
    bool isWindowedFullscreen = false;
    int stackingIndex = 0;
    std::optional<QSizeF> requestedMinSize;
    std::optional<QSizeF> requestedMaxSize;
    DecorationState focusRing;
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

struct WorkspaceSlot
{
    QString output;
    std::size_t index = 0;
};

struct RestorePlacement
{
    WorkspaceId workspace = 0;
    std::optional<WorkspaceSlot> slot;
    bool revivesWorkspace = false;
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

struct ActionResult
{
    bool ok = true;
    QString error;
};

enum class OverviewRequest
{
    Open,
    Close,
    Toggle
};

struct StackWindow
{
    WindowId id = 0;
    QRectF frame;
    bool floating = false;
    bool sticky = false;
    bool operator==(const StackWindow &) const = default;
};

struct StackWorkspace
{
    WorkspaceId id = 0;
    int index = 0;
    QString name;
    bool isActive = false;
    bool isEmpty = true;
    QList<StackWindow> windows;
    bool operator==(const StackWorkspace &) const = default;
};

struct StackDropHint
{
    int row = 0;
    QRectF frame;
    bool operator==(const StackDropHint &) const = default;
};

struct StackDrag
{
    int row = 0;
    StackWindow window;
    bool operator==(const StackDrag &) const = default;
};

struct WorkspaceStack
{
    QString output;
    QRectF geometry;
    QRectF workArea;
    QRectF tileArea;
    double gap = 0;
    double position = 0;
    int activeIndex = 0;
    QList<StackWorkspace> workspaces;
    std::optional<StackDropHint> dropHint;
    std::optional<StackDrag> dragged;
    bool operator==(const WorkspaceStack &) const = default;
};

struct FocusReach
{
    std::optional<WindowId> focused;
    QList<QList<WindowId>> columns;
    QList<qsizetype> activeTiles;
    qsizetype activeColumn = 0;
    bool wrapsColumns = false;
    std::optional<WindowId> above;
    std::optional<WindowId> below;
    bool operator==(const FocusReach &) const = default;
};

struct WindowDragOptions
{
    bool canvas = false;
};

struct Hooks
{
    std::function<void(WindowId)> closeWindow;
    std::function<void(const QString &)> spawn;
    std::function<void(const QString &, const QStringList &)> runWidgetTool;
    std::function<void(OverviewRequest)> requestOverview;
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
    void setMaxWorkspaces(int count);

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
    void focusWindow(WindowId id);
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

    bool beginWindowDrag(WindowId id, const QPointF &pointer, const WindowDragOptions &options = {});
    void updateWindowDrag(const QPointF &pointer, const QString &output);
    void setWindowDragWorkspace(std::optional<WorkspaceId> workspace);
    bool toggleWindowDragFloating();
    void endWindowDrag();
    void cancelWindowDrag();
    void releaseCanvasViews();
    bool beginResize(WindowId id, quint8 edges);
    void updateResize(const QPointF &delta);
    void endResize();
    void beginDataDrag();
    void dataDragEdgeScroll(const QString &output, const QPointF &pointer, qint64 timestampMs);
    void endDataDrag();

    void tickAnimations();
    bool isAnimating() const;
    bool isWorkspaceTransitioning() const;

    QList<WindowState> windowStates() const;
    std::optional<WindowState> windowState(WindowId id) const;
    QList<WorkspaceState> workspaceStates() const;
    QList<OutputViewState> outputViewStates() const;
    QList<WorkspaceStack> workspaceStacks() const;
    std::optional<FocusReach> focusReach(const QString &output) const;
    QList<OutputState> outputStates() const;
    std::optional<WindowId> focusedWindow() const;
    std::optional<WindowId> movingWindow() const;
    std::optional<WindowId> windowAt(const QPointF &globalPos) const;
    std::optional<WindowHit> hitAt(const QPointF &globalPos) const;

    void focusWorkspace(const QString &output, int index);
    void moveWorkspace(const QString &output, int index, int toIndex);
    void setWindowMemory(const WindowMemory &memory);
    const WindowMemory &windowMemory() const;
    Anim::Duration timeUntilStartupEnds() const;
    void refreshRules();

    struct Private;

private:
    friend struct ConsistencyCheck;
    friend struct LayoutSession;

    std::unique_ptr<Private> d;
};

}
