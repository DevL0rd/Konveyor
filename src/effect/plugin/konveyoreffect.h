#pragma once

#include "config/types.h"
#include "document/apprules.h"
#include "kwin/paintresult.h"
#include "layout/common/desktoppeek.h"
#include "layout/common/metahold.h"
#include "layout/engine/engine.h"

#include <effect/effect.h>

#include <QJsonDocument>

#include <memory>
#include <optional>
#include <utility>

namespace KWin
{
class Window;
struct KeyboardKeyEvent;
}

namespace Konveyor
{

class AccentColor;
class ConfigManager;
class DBusService;
class DecorationLayer;
class DesktopSync;
class InputFilter;
class OutputRegistry;
class ShortcutManager;
class WindowApplier;
class WindowRegistry;

using PaintWindowResult = decltype(std::declval<KWin::Effect &>().paintWindow(std::declval<const KWin::RenderTarget &>(),
    std::declval<const KWin::RenderViewport &>(), std::declval<KWin::EffectWindow *>(), 0, std::declval<const KWin::Region &>(),
    std::declval<KWin::WindowPaintData &>()));

class KonveyorEffect : public KWin::Effect
{
    Q_OBJECT

public:
    KonveyorEffect();
    ~KonveyorEffect() override;

    bool isActive() const override;
    bool borderActivated(KWin::ElectricBorder border) override;
    void prePaintScreen(KWin::ScreenPrePaintData &data) override;
    KWinPaint::ScreenResult paintScreen(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport, int mask,
        const KWin::Region &deviceRegion, KWin::LogicalOutput *screen) override;
    void postPaintScreen() override;
    void prePaintWindow(KWin::RenderView *view, KWin::EffectWindow *w, KWin::WindowPrePaintData &data) override;
    PaintWindowResult paintWindow(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport, KWin::EffectWindow *w,
        int mask, const KWin::Region &deviceRegion, KWin::WindowPaintData &data) override;
    KWinPaint::WindowResult drawWindow(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport, KWin::EffectWindow *w,
        int mask, const KWin::Region &deviceRegion, KWin::WindowPaintData &data) override;
    bool blocksDirectScanout() const override;

private Q_SLOTS:
    void systemShuttingDown(bool starting);

private:
    void installInputFilter();
    void installGestureFilters();
    void startDBusService();
    void connectRegistries();
    void connectWindowLifecycle();
    void connectWindowState();
    void handleWindowSizeCommitted(Layout::WindowId id, const QSizeF &size);
    void handleClientRequestedSize(Layout::WindowId id, const QSizeF &size);
    void connectOutputs();
    void connectDragAndDrop();
    QJsonDocument windowsJson() const;
    QJsonDocument workspacesJson() const;
    QJsonDocument outputsJson() const;
    QJsonDocument focusedWindowJson() const;
    QJsonDocument focusedOutputJson() const;
    QJsonDocument bindsJson() const;
    QJsonDocument lastBindJson() const;
    QJsonDocument signalsJson() const;
    std::optional<Settings::AppPlace> appPlace(Layout::WindowId id) const;
    QJsonDocument appRulesJson(const QString &json) const;
    QString setAppRuleJson(const QString &json);
    QString setConfigJson(const QString &json);
    void applyHotCorners(const Config::Config &config);
    void handlePointerMotion(const QPointF &position, qint64 timestampMs);
    void trackEdgeHover(const QPointF &position);
    bool edgeSwitchBlocked() const;
    void switchColumnAtEdge();
    void resetEdgeHover();
    void startMetaHold();
    void configureMetaHold(const Config::Config &config);
    bool handleMetaKey(int key, bool pressed, Qt::KeyboardModifiers modifiers);
    bool handleMetaPointer(bool used);
    void minimapClicked();
    void runMetaHoldStep(const Layout::MetaHoldStep &step);
    bool metaHoldStageAllowed() const;
    void trackPeekPointer(const QPointF &position);
    bool peekBlocked() const;
    void beginPeek();
    void endPeek();
    void placePeekedWindow(QList<Layout::WindowState> &states) const;
    bool stepPeek();
    void finishPeek();
    QPointF interactionPoint() const;
    bool routeGesture(bool consumed);
    bool handleTouchDown(qint32 id, const QPointF &position, qint64 timestampMs);
    bool handleTouchMotion(qint32 id, const QPointF &position, qint64 timestampMs);
    bool handleTouchUp(qint32 id, qint64 timestampMs);
    bool holdsToDecide(Layout::WindowId id, int phase);
    void decidePendingTouchMove(qint64 timestampMs);
    void requestOverview(Layout::OverviewRequest request);
    bool overviewShown() const;
    bool togglesOverview(const KWin::KeyboardKeyEvent &event) const;
    bool hintKeyTaken(QChar letter) const;
    std::optional<Config::Action> keyAction(const KWin::KeyboardKeyEvent &event) const;
    void startOverview();
    void connectOverviewLifecycle();
    void followActiveWindow();
    void followActiveWindowAfterClose();
    void onActiveWindowChanged();
    void followActiveOutput(const QString &name);
    void moveActiveOutputHome(Layout::WindowId id);
    void keepOnHomeOutput(Layout::WindowId id);
    void applyFocusRequest();
    KWin::Window *windowToFollowAt(const QPointF &position) const;
    void focusWindowUnderPointer(const QPointF &position);
    void followPointerFocus();
    bool switchToTabUnderPointer(const QPointF &position);
    void warpPointerTo(Layout::WindowId id);
    bool isFloatingWindow(Layout::WindowId id) const;
    bool adoptFloatingGeometry(Layout::WindowId id, KWin::Window *window);
    void handleTitlebarDrag(Layout::WindowId id, KWin::Window *window, int phase);
    void endTitlebarDrag();
    void cancelTouchMoveResize();
    bool trackTouchMoveResize(KWin::Window *window, int phase);
    void handleTouchCancel();
    void handleWindowMove(Layout::WindowId id, KWin::Window *window, int phase);
    void followFloatingWindow(Layout::WindowId id, KWin::Window *window, bool isMove, int phase);
    void markMoveCancelled();
    bool toggleDragFloating();
    void handleWindowResize(Layout::WindowId id, KWin::Window *window, int phase);
    void connectDesktopSync();
    void applyConfig(const Config::Config &config);
    void onWindowAdded(Layout::WindowId id, KWin::Window *window);
    void rememberHiddenPlacement(KWin::Window *window, const Layout::RestorePlacement &placement);
    void takeHandedOverHiddenPlacements();
    void startLayoutRestore();
    void watchForSessionEnd();
    void sessionIsEnding();
    void sessionContinues();
    void sessionContinuesWith(const KWin::Window *window);
    bool restoreFromLastSession(Layout::WindowId id, KWin::Window *window);
    void scheduleLayoutSave();
    void saveLayout();
    void applyLayoutRestoreSetting(bool enabled);
    void adoptOntoKdeDesktop(Layout::WindowId id, KWin::Window *window);
    void showOnAllDesktopsByRule(Layout::WindowId id, KWin::Window *window);
    bool placedBefore(KWin::Window *first, KWin::Window *second) const;
    void observeMonitorOverlay(KWin::Window *window);
    void forgetMonitorOverlay(KWin::Window *window);
    void placeMonitorOverlays(Layout::WindowId id);
    void placeMonitorPanels(Layout::WindowId id);
    void onInteractive(Layout::WindowId id, bool isMove, int phase);
    void trackMove(Layout::WindowId id, int phase);
    void holdQuickTiling(Layout::WindowId id);
    void releaseQuickTiling();
    void endMoveIntoFullscreen(const QList<Layout::WindowState> &states);
    void flush();
    void stepAnimations();
    Layout::Engine &changeEngine();
    const Layout::Engine &readEngine() const;
    void acknowledgeSettledModeChanges(const QList<Layout::WindowState> &states);
    void updateDecorations(const QList<Layout::WindowState> &states);
    void connectCornerCuts();
    void updateCornerCuts(const QList<Layout::WindowState> &states);
    void updateDropHint(const QList<Layout::WindowState> &states);
    void updateDraggedOpacity(const QList<Layout::WindowState> &states);
    bool isDragged(KWin::Window *window) const;
    void updateHomeOutputs(const QList<Layout::WindowState> &states);
    std::optional<QRectF> spillHome(KWin::Window *window) const;
    bool hasSpill() const;
    void scheduleFlush();
    Layout::Hooks makeHooks();
    Layout::ActionResult performAction(const Config::Action &action, std::optional<Layout::WindowId> target = std::nullopt);
    Layout::ActionResult cycleNonResizableWidth(const Config::Action &action, std::optional<Layout::WindowId> target);
    QString performActionJson(const QString &json);

    struct Private;
    std::unique_ptr<Private> d;
};

}
