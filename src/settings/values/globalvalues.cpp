#include "values/configvalues.h"

namespace Konveyor::Settings
{

namespace
{

QVariantMap edgeScrollValue(const Config::DndEdgeScroll &scroll)
{
    return {
        {QStringLiteral("trigger"), scroll.triggerSize},
        {QStringLiteral("delay-ms"), scroll.delayMs},
        {QStringLiteral("max-speed"), scroll.maxSpeed},
    };
}

QVariantMap animationValue(const Config::AnimationParams &params)
{
    static const QStringList curves {QStringLiteral("linear"), QStringLiteral("ease-out-quad"), QStringLiteral("ease-out-cubic"),
        QStringLiteral("ease-out-expo"), QStringLiteral("cubic-bezier")};
    QVariantMap value {{QStringLiteral("enabled"), params.enabled}};
    if (const auto *spring = std::get_if<Config::SpringParams>(&params.kind)) {
        value.insert(QStringLiteral("kind"), QStringLiteral("spring"));
        value.insert(QStringLiteral("damping-ratio"), spring->dampingRatio);
        value.insert(QStringLiteral("stiffness"), spring->stiffness);
        value.insert(QStringLiteral("epsilon"), spring->epsilon);
        return value;
    }
    const auto &easing = std::get<Config::EasingParams>(params.kind);
    value.insert(QStringLiteral("kind"), QStringLiteral("easing"));
    value.insert(QStringLiteral("duration-ms"), easing.durationMs);
    value.insert(QStringLiteral("curve"), curves.at(static_cast<qsizetype>(easing.curve)));
    value.insert(QStringLiteral("bezier"), QVariantList {easing.x1, easing.y1, easing.x2, easing.y2});
    return value;
}

void insertAnimations(QVariantMap &values, const Config::Animations &animations)
{
    values.insert(QStringLiteral("animations/enabled"), animations.enabled);
    values.insert(QStringLiteral("animations/reduce-motion"), animations.reduceMotion);
    values.insert(QStringLiteral("animations/slowdown"), animations.slowdown);
    const QList<std::pair<QString, const Config::AnimationParams *>> entries {
        {QStringLiteral("workspace-switch"), &animations.workspaceSwitch},
        {QStringLiteral("window-open"), &animations.windowOpen},
        {QStringLiteral("horizontal-view-movement"), &animations.horizontalViewMovement},
        {QStringLiteral("window-movement"), &animations.windowMovement},
        {QStringLiteral("window-resize"), &animations.windowResize},
        {QStringLiteral("overview-zoom"), &animations.overviewZoom},
        {QStringLiteral("overview-hover"), &animations.overviewHover},
    };
    for (const auto &[name, params] : entries) {
        values.insert(QStringLiteral("animations/") + name, animationValue(*params));
    }
}

QString tapValue(Config::TapAction action)
{
    static const QStringList names {
        QStringLiteral("off"), QStringLiteral("cycle-width"), QStringLiteral("kontrol-panel"), QStringLiteral("toggle-overview")};
    return names.at(static_cast<qsizetype>(action));
}

QVariantMap multiTouchValue(const Config::MultiTouch &touch)
{
    return {
        {QStringLiteral("enabled"), touch.enabled},
        {QStringLiteral("swipe-fingers"), touch.swipeFingers},
        {QStringLiteral("pinch-fingers"), touch.pinchFingers},
        {QStringLiteral("natural-swipe"), touch.naturalSwipe},
        {QStringLiteral("horizontal-swipe"),
            touch.horizontalSwipe == Config::HorizontalSwipe::ScrollView ? QStringLiteral("scroll-view") : QStringLiteral("off")},
        {QStringLiteral("vertical-swipe"),
            touch.verticalSwipe == Config::VerticalSwipe::SwitchWorkspace ? QStringLiteral("switch-workspace") : QStringLiteral("off")},
        {QStringLiteral("pinch"), touch.pinch == Config::PinchAction::Zoom ? QStringLiteral("zoom") : QStringLiteral("off")},
        {QStringLiteral("window-swipe-fingers"), touch.windowSwipeFingers},
        {QStringLiteral("window-horizontal-swipe"),
            touch.windowHorizontalSwipe == Config::WindowHorizontalSwipe::ConsumeOrExpel ? QStringLiteral("consume-or-expel")
                                                                                         : QStringLiteral("off")},
        {QStringLiteral("window-vertical-swipe"),
            touch.windowVerticalSwipe == Config::WindowVerticalSwipe::MoveWindow ? QStringLiteral("move-window") : QStringLiteral("off")},
        {QStringLiteral("long-press-to-move"), touch.longPressToMove},
        {QStringLiteral("long-press-ms"), touch.longPressMs},
        {QStringLiteral("three-finger-tap"), tapValue(touch.threeFingerTap)},
        {QStringLiteral("four-finger-tap"), tapValue(touch.fourFingerTap)},
        {QStringLiteral("five-finger-tap"), tapValue(touch.fiveFingerTap)},
    };
}

QVariantMap overviewValue(const Config::Overview &overview)
{
    return {
        {QStringLiteral("enabled"), overview.enabled},
        {QStringLiteral("backdrop-dim"), overview.backdropDim},
        {QStringLiteral("offscreen-indicators"), overview.offscreenIndicators},
    };
}

QString minimapWorkspacesName(Config::MinimapWorkspaces workspaces)
{
    switch (workspaces) {
    case Config::MinimapWorkspaces::Current:
        return QStringLiteral("current");
    case Config::MinimapWorkspaces::Adjacent:
        return QStringLiteral("adjacent");
    case Config::MinimapWorkspaces::All:
        return QStringLiteral("all");
    }
    Q_UNREACHABLE();
}

QVariantMap minimapValue(const Config::Minimap &minimap)
{
    return {
        {QStringLiteral("enabled"), minimap.enabled},
        {QStringLiteral("delay-ms"), minimap.delayMs},
        {QStringLiteral("size"), minimap.size},
        {QStringLiteral("max-width"), minimap.maxWidth},
        {QStringLiteral("workspaces"), minimapWorkspacesName(minimap.workspaces)},
        {QStringLiteral("windows"), minimap.windows == Config::MinimapWindows::Live ? QStringLiteral("live") : QStringLiteral("outlines")},
        {QStringLiteral("shortcut-hint"), minimap.shortcutHint},
    };
}

}

QVariantMap globalValues(const Config::Config &config)
{
    static const QStringList warpModes {QString(), QStringLiteral("center-xy"), QStringLiteral("center-xy-always")};
    const Config::Input &input = config.input;
    const Config::Gestures &gestures = config.gestures;
    QVariantMap values {
        {QStringLiteral("hide-desktop-widgets"), config.hideDesktopWidgets},
        {QStringLiteral("fill-panels-on-maximize"), config.fillPanelsOnMaximize},
        {QStringLiteral("disable-minimize"), config.disableMinimize},
        {QStringLiteral("experiments/prevent-fullscreen-minimize"), config.experiments.preventFullscreenMinimize},
        {QStringLiteral("experiments/prevent-fullscreen-exit"), config.experiments.preventFullscreenExit},
        {QStringLiteral("experiments/peek-desktop"),
            QVariantMap {{QStringLiteral("enabled"), config.experiments.peekDesktop.enabled},
                {QStringLiteral("delay-ms"), config.experiments.peekDesktop.delayMs}}},
        {QStringLiteral("overview"), overviewValue(config.overview)},
        {QStringLiteral("minimap"), minimapValue(config.minimap)},
        {QStringLiteral("overview-effects"), overviewEffectsValues(config.overviewEffects)},
        {QStringLiteral("zoom"),
            QVariantMap {
                {QStringLiteral("magnifier"), config.zoom.magnifier}, {QStringLiteral("touchpad-speed"), config.zoom.touchpadSpeed}}},
        {QStringLiteral("config-notification/disable-failed"), config.configNotificationDisableFailed},
        {QStringLiteral("input/focus-follows-mouse"), input.focusFollowsMouse},
        {QStringLiteral("input/warp-mouse-to-focus"), input.warpMouseToFocus},
        {QStringLiteral("input/warp-mouse-to-focus/mode"), warpModes.at(static_cast<qsizetype>(input.warpMouseMode))},
        {QStringLiteral("input/workspace-auto-back-and-forth"), input.workspaceAutoBackAndForth},
        {QStringLiteral("input/focus-keys-follow-mouse"), input.focusKeysFollowMouse},
        {QStringLiteral("input/mod-key"), input.modKey},
        {QStringLiteral("gestures/dnd-edge-view-scroll"), edgeScrollValue(gestures.dndEdgeViewScroll)},
        {QStringLiteral("gestures/dnd-edge-workspace-switch"), edgeScrollValue(gestures.dndEdgeWorkspaceSwitch)},
        {QStringLiteral("gestures/hot-corners"),
            QVariantMap {
                {QStringLiteral("enabled"), gestures.hotCorners.enabled},
                {QStringLiteral("top-left"), gestures.hotCorners.topLeft},
                {QStringLiteral("top-right"), gestures.hotCorners.topRight},
                {QStringLiteral("bottom-left"), gestures.hotCorners.bottomLeft},
                {QStringLiteral("bottom-right"), gestures.hotCorners.bottomRight},
            }},
        {QStringLiteral("gestures/edge-switch-columns"),
            QVariantMap {
                {QStringLiteral("enabled"), gestures.edgeSwitchColumns.enabled},
                {QStringLiteral("delay-ms"), gestures.edgeSwitchColumns.delayMs},
                {QStringLiteral("monitor-edges"),
                    gestures.edgeSwitchColumns.monitorEdges == Config::EdgeSwitchMonitorEdges::All ? QStringLiteral("all")
                                                                                                   : QStringLiteral("outer")},
            }},
        {QStringLiteral("gestures/touchpad"), multiTouchValue(gestures.touchpad)},
        {QStringLiteral("gestures/touchscreen"), multiTouchValue(gestures.touchscreen)},
        {QStringLiteral("gestures/resize-tiled-windows"), gestures.resizeTiledWindows},
        {QStringLiteral("gestures/titlebar-drag"),
            gestures.titlebarDrag == Config::TitlebarDrag::MoveWindow ? QStringLiteral("move-window") : QStringLiteral("scroll-view")},
    };
    insertAnimations(values, config.animations);
    values.insert(QStringLiteral("border-styles"), borderStyleValues(config.borderStyles));
    return values;
}

}
