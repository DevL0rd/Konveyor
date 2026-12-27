#pragma once

#include "layout/engine/savedlayout.h"
#include "layout/monitor/monitor.h"

#include <QHash>

#include <cstddef>
#include <functional>
#include <optional>
#include <vector>

namespace Konveyor::Layout
{

QString monitorProfileName(const Config::Config &config, const OutputArea &area);

struct DragOrigin
{
    RestorePlacement placement;
    QString output;
    std::size_t workspaceIndex = 0;
    WindowMode mode = WindowMode::Normal;
    bool focused = false;
};

struct WindowDrag
{
    bool moving = false;
    WindowId window = 0;
    QPointF pointerDelta;
    QPointF pointerRatio;
    QPointF lastPointer;
    std::optional<Tile> tile;
    QString output;
    QPointF pointerPos;
    ColumnWidth width;
    bool fillsWidth = false;
    bool isFloating = false;
    DragOrigin origin;
    std::optional<WorkspaceId> targetWorkspace;
    bool canvas = false;
    QSizeF canvasSize;
    QPointF canvasOffset;
    std::optional<DropSlot> canvasSlot;

    QPointF renderLocation() const;
};

struct NewWindowPlan
{
    EffectiveWindowRules rules;
    bool isFloating = false;
    bool fillsWidth = false;
    bool wantsFullscreen = false;
    bool wantsMaximized = false;
    std::optional<Config::PresetSize> width;
    std::optional<Config::PresetSize> height;
    std::size_t monitorIndex = 0;
    std::optional<WorkspaceId> workspace;
    std::optional<WindowId> parent;
    std::optional<QSize> nativeSize;
    Activation activate = Activation::Smart;
};

struct WorkspaceRenderContext
{
    QPointF origin;
    double renderY = 0;
    double targetY = 0;
    QString output;
    int index = 0;
    bool onActive = false;
    bool visible = true;
};

struct RestoreSlot
{
    SavedWindow saved;
    std::optional<WindowId> window;
};

using RestoredWorkspaces = QHash<std::pair<QString, int>, WorkspaceId>;

struct Engine::Private
{
    Private(Anim::Clock &clock, Hooks hooks);

    Anim::Clock clock;
    Hooks hooks;
    Config::Config config;
    OptionsPtr options;
    std::vector<Monitor> monitors;
    std::vector<Workspace> orphanWorkspaces;
    std::size_t activeMonitorIndex = 0;
    QHash<QString, OutputInfo> outputInfos;
    QHash<QString, WorkspaceId> lastActiveWorkspace;
    QHash<WindowId, quint64> focusOrder;
    quint64 focusCounter = 0;
    std::optional<WindowId> focused;
    std::optional<WindowId> announcedFocus;
    bool layoutFocused = true;
    std::optional<WindowDrag> windowDrag;
    std::optional<std::pair<QString, QPointF>> dataDragPointer;
    bool edgeScrolling = false;
    std::optional<WorkspaceId> viewGestureWorkspace;
    QString switchGestureOutput;
    std::optional<WindowId> resizeWindow;
    bool nativeDesktopPresentation = false;
    std::optional<int> maxWorkspaces;
    Anim::Duration startupTime;
    bool rulesAtStartup = true;
    WindowMemory windowMemory;
    QList<RestoreSlot> restoreSlots;
    RestoredWorkspaces restoredWorkspaces;

    bool atStartup() const;
    OutputArea areaFor(const OutputInfo &info) const;
    QPointF originOf(const QString &outputName) const;
    bool usesWorkspaceMotion(const Monitor &monitor) const;
    std::vector<double> workspaceRenderOffsets(const Monitor &monitor) const;
    std::optional<StackDrag> stackDrag(const Monitor &monitor, const QHash<WindowId, WindowState> &states, QPointF origin) const;
    void requestOverview(OverviewRequest request);

    Monitor *activeMonitor();
    Workspace *activeWorkspace();
    Monitor *monitorByName(const QString &name);
    std::optional<std::size_t> monitorIndexByName(const QString &name) const;
    Monitor *monitorOf(WindowId id);
    Workspace *workspaceOf(WindowId id);
    Tile *tileOf(WindowId id);
    Workspace *workspaceById(WorkspaceId id);
    std::optional<std::size_t> monitorIndexOf(WindowId id) const;
    std::vector<Workspace *> allWorkspaces();
    void rememberWindows();
    void applyRememberedSize(NewWindowPlan &plan, const QString &appId, const Config::Layout &layout) const;
    bool appHasWindow(const QString &appId) const;
    bool placeInAppGroup(Tile &tile, const NewWindowPlan &plan, Workspace &workspace, MonitorAddRequest &request);
    struct AppStackRequest
    {
        bool activate = false;
        std::size_t maxRows = 1;
        bool byPlacement = false;
    };
    void stackIntoColumns(
        std::size_t monitorIndex, Workspace &workspace, const std::vector<std::size_t> &columns, Tile tile, const AppStackRequest &stack);
    void reflowMonitorLayout(Monitor &monitor, const Config::Layout &previous);

    std::optional<WindowId> target(std::optional<WindowId> requested) const;
    Workspace *workspaceForTarget(std::optional<WindowId> requested);

    void refresh();
    void refreshWorkspaces();
    bool focusWindow(WindowId id);
    void takeLayoutFocus();
    void updateFocus();
    bool resolveRules();
    bool resolveWorkspaceRules(Workspace &workspace, std::vector<WindowId> &changed);
    std::size_t namedWorkspaceSlot(const std::vector<Workspace> &workspaces, const QString &name) const;
    void ensureNamedWorkspaces();
    void applyNamedWorkspaceLayouts();
    void applyNamedWorkspaceHomes(const QList<Config::NamedWorkspace> &previous);
    std::optional<std::size_t> homeMonitorOf(const Workspace &workspace) const;
    void sendHome(std::vector<Workspace> workspaces);
    void moveHome(WorkspaceId id);
    void followWindowsOnAllDesktops();
    void forgetRemovedWorkspaceNames(const QList<Config::NamedWorkspace> &previous);
    void applyOptions();

    NewWindowPlan planNewWindow(const WindowProperties &properties, const QString &preferredOutput, ActivationPolicy policy) const;
    std::optional<std::size_t> monitorForNewWindow(
        const NewWindowPlan &plan, const WindowProperties &properties, const QString &preferredOutput) const;
    Workspace *workspaceForNewWindow(NewWindowPlan &plan);
    Workspace *workspaceForPlacement(const NewWindowPlan &plan);
    void restorePresentation(Workspace &workspace, WindowId id, const RestorePlacement &restore);
    void finishPlacement(WindowId id, const NewWindowPlan &plan, const std::optional<RestorePlacement> &restore);
    void placeNewWindow(
        WindowId id, const WindowProperties &properties, const NewWindowPlan &plan, const std::optional<RestorePlacement> &restore);
    bool placeRestored(Tile &tile, const NewWindowPlan &plan, const RestorePlacement &restore, MonitorAddRequest &request);
    QRectF floatingFrameOf(const Workspace &workspace, WindowId id) const;
    void restoreFloatingFrame(WindowId id, const QRectF &frame);
    bool isLockedToOutputSize(WindowId id);
    bool isRestoring() const;
    const RestoreSlot *restoreSlotOf(WindowId id) const;
    RestoreSlot *freeRestoreSlot(const WindowProperties &properties);
    RestoreSlot *betterRestoreSlot(const RestoreSlot &current, const WindowProperties &properties);
    WorkspaceId restoreWorkspace(Monitor &monitor, const SavedWindow &saved);
    const RestoreSlot *restoredNeighbour(const Tile &tile, const RestoreSlot &slot) const;
    void restoreColumn(RestorePlacement &placement, const Workspace &workspace, const RestoreSlot &slot) const;
    RestorePlacement restorePlacement(const RestoreSlot &slot, const QString &preferredOutput, QString &output);
    void presentOverOutput(WindowId id);

    std::optional<std::size_t> monitorInDirection(const QString &direction) const;

    void moveWindowToMonitor(
        std::optional<WindowId> window, std::size_t monitorIndex, bool activate, std::optional<std::size_t> workspaceIndex);
    void moveColumnToMonitor(std::size_t monitorIndex, bool activate, std::optional<std::size_t> workspaceIndex);
    void moveWorkspaceToMonitor(std::size_t monitorIndex);
    std::vector<std::pair<std::size_t, WorkspaceId>> occupiedWorkspacesOutside(std::size_t monitorIndex) const;
    bool activateOnMonitor(std::size_t monitorIndex, const Workspace &workspace);
    void revealWindowOnMonitor(std::size_t monitorIndex, WindowId window, WorkspaceId fallback);
    void moveAllWindowsToMonitor(std::size_t monitorIndex);

    void appendWorkspaceStates(QList<WindowState> &states, const Workspace &workspace, const WorkspaceRenderContext &context) const;
    std::optional<StackDropHint> dropHintSlot(const Monitor &monitor) const;
    std::optional<QRectF> dropHintRect(const Monitor &monitor) const;
    void appendMovedWindowState(QList<WindowState> &states) const;

    void beginInteractiveMoving(const QString &output);
    void pullDraggedTile(QPointF delta, const QString &output);
    void liftDraggedTile();
    void finishCanvasDrag(WindowDrag move);
    void placeDroppedTile(Monitor &monitor, std::size_t workspaceIndex, const DropSlot &position, double workspaceY, bool activate);
    void stopEdgeScroll();
    void finishResize();
    void edgeScrollAt(Monitor &monitor, QPointF local);
    void scrollDragEdges();
    void beginDragEdgeScroll();
    void updateCanvasDropHint(Monitor &monitor);
    void continueEdgeScroll();
    void moveDragToActiveOutput();
    void updateDropHint();
    Monitor::InsertTarget dragInsertTarget(const Monitor &monitor) const;
    void setDragFloating(bool floating);
    void placeDragPointerOnFloatingTile();
    void interactiveMoveFinish();
    void dropDraggedWindow(std::optional<WindowId> window);
    void returnDraggedTile(WindowDrag &move);
    void dropInteractiveTile(Monitor &monitor, const Monitor::InsertTarget &insertTarget);
};

using ActionHandler = std::function<ActionResult(Engine::Private &, const Config::Action &, std::optional<WindowId>)>;
using ActionTable = QHash<QString, ActionHandler>;

const ActionTable &actionTable();

QString actionArgument(const Config::Action &action, int index);
std::optional<QString> actionProperty(const Config::Action &action, const QString &name);
ActionResult actionError(const QString &message);
std::optional<WindowId> actionWindowId(const Config::Action &action, std::optional<WindowId> fallback);
bool actionFlag(const Config::Action &action, const QString &name, bool fallback);

void addEngineAction(ActionTable &table, const char *name, ActionHandler handler);
void addWorkspaceAction(ActionTable &table, const char *name, void (*fn)(Workspace &));
void addTargetAction(ActionTable &table, const char *name, void (*fn)(Workspace &, std::optional<WindowId>));
void addMonitorAction(ActionTable &table, const char *name, void (*fn)(Monitor &));
void addForwardedAction(ActionTable &table, const char *name);

void registerFocusActions(ActionTable &table);
void registerMoveActions(ActionTable &table);
void registerWorkspaceActions(ActionTable &table);
void registerMonitorActions(ActionTable &table);
void registerSizeActions(ActionTable &table);
void registerWindowActions(ActionTable &table);
void registerCompositorActions(ActionTable &table);

}
