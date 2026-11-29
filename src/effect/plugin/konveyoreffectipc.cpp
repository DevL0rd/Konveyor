#include "plugin/konveyoreffect_p.h"

#include <KNotification>

namespace Konveyor
{

namespace
{

bool isFullscreen(const Layout::WindowState &state)
{
    return state.sizingMode == Layout::WindowMode::Fullscreen || state.requestedSizingMode == Layout::WindowMode::Fullscreen;
}

bool isAtNativeWidthEdge(const Layout::WindowState &state, bool forwards)
{
    if (!state.widthPresetIndex || !state.nativeWidthSuccessorIndex || state.widthPresetCount <= 0 || state.isExpansionForceResizable) {
        return false;
    }
    const int successor = *state.nativeWidthSuccessorIndex;
    const int predecessor = (successor + state.widthPresetCount - 1) % state.widthPresetCount;
    return forwards ? *state.widthPresetIndex == predecessor : *state.widthPresetIndex == successor;
}

Ipc::WindowIdentity identityOf(Layout::WindowId id, KWin::Window *window)
{
    return {id, window->caption(), window->resourceClass(), window->pid(), window->internalId().toString()};
}

void notifyForceResizable(KWin::Window *window, const QString &appId, bool enabled)
{
    auto *notification = new KNotification(QStringLiteral("notification"), KNotification::CloseOnTimeout);
    notification->setComponentName(QStringLiteral("plasma_workspace"));
    notification->setTitle(enabled ? QStringLiteral("Force resizing enabled") : QStringLiteral("Force resizing disabled"));
    notification->setText(window->caption().isEmpty() ? appId : window->caption());
    notification->setIconName(QStringLiteral("transform-scale"));
    notification->sendEvent();
}

}

void KonveyorEffect::startDBusService()
{
    d->dbus = std::make_unique<DBusService>(DBusHandlers {
        [this] { return windowsJson(); },
        [this] { return workspacesJson(); },
        [this] { return outputsJson(); },
        [this] { return focusedWindowJson(); },
        [this] { return focusedOutputJson(); },
        [this] { return bindsJson(); },
        [this](const QString &json) { return performActionJson(json); },
        [this](const QString &path) {
            if (QDir::isRelativePath(path) && !path.isEmpty()) {
                return QStringLiteral("LoadConfigFile needs an absolute path, got %1").arg(path);
            }
            return d->config.load(path);
        },
        [this] { return overviewShown(); },
        [this] { return lastBindJson(); },
        [this] { return QJsonDocument(Ipc::gesturesToJson(d->gestures.config())); },
        [this](const QString &json) { return appRulesJson(json); },
        [this](const QString &json) { return setAppRuleJson(json); },
        [this](const QString &json) { return setConfigJson(json); },
        [this] { return signalsJson(); },
        [this] { return d->overview->status(); },
        [this] { return d->overview->zoomTrace(); },
    });
    d->dbus->registerService();
}

QJsonDocument KonveyorEffect::windowsJson() const
{
    QJsonArray array;
    const QList<Layout::WindowState> states = readEngine().windowStates();
    for (const Layout::WindowState &state : states) {
        if (KWin::Window *window = d->windows.windowOf(state.id)) {
            array.append(Ipc::windowToJson(identityOf(state.id, window), state));
        }
    }
    return QJsonDocument(array);
}

QJsonDocument KonveyorEffect::workspacesJson() const
{
    QJsonArray array;
    const QList<Layout::WorkspaceState> states = readEngine().workspaceStates();
    for (const Layout::WorkspaceState &state : states) {
        array.append(Ipc::workspaceToJson(state));
    }
    return QJsonDocument(array);
}

QJsonDocument KonveyorEffect::outputsJson() const
{
    QJsonArray array;
    const QList<Layout::OutputInfo> infos = d->outputs.outputs();
    for (const Layout::OutputInfo &info : infos) {
        array.append(Ipc::outputToJson(info));
    }
    return QJsonDocument(array);
}

QJsonDocument KonveyorEffect::focusedWindowJson() const
{
    const std::optional<Layout::WindowId> id = readEngine().focusedWindow();
    KWin::Window *window = id ? d->windows.windowOf(*id) : nullptr;
    const std::optional<Layout::WindowState> state = id ? readEngine().windowState(*id) : std::nullopt;
    if (!window || !state) {
        return QJsonDocument();
    }
    return QJsonDocument(Ipc::windowToJson(identityOf(*id, window), *state));
}

QJsonDocument KonveyorEffect::focusedOutputJson() const
{
    QJsonArray array;
    const std::optional<QString> name = readEngine().focusedOutput();
    const QList<Layout::OutputInfo> infos = d->outputs.outputs();
    for (const Layout::OutputInfo &info : infos) {
        if (name && info.name == *name) {
            array.append(Ipc::outputToJson(info));
        }
    }
    return QJsonDocument(array);
}

QJsonDocument KonveyorEffect::bindsJson() const
{
    QJsonArray array;
    const QList<Config::Bind> binds = d->shortcuts.binds();
    for (const Config::Bind &bind : binds) {
        array.append(Ipc::bindToJson(bind));
    }
    return QJsonDocument(array);
}

QString KonveyorEffect::performActionJson(const QString &json)
{
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(json.toUtf8(), &error);
    if (error.error != QJsonParseError::NoError) {
        return QStringLiteral("invalid action JSON: %1").arg(error.errorString());
    }
    if (!document.isObject()) {
        return QStringLiteral("invalid action JSON: expected an object");
    }
    if (document.object().contains(QStringLiteral("debug"))) {
        return d->overview->debugAction(document.object());
    }
    const auto request = Ipc::actionFromJson(document.object());
    if (!request) {
        return request.error();
    }
    if (request->target && !d->windows.windowOf(*request->target)) {
        return QStringLiteral("no window with id %1").arg(*request->target);
    }
    const Layout::ActionResult result = performAction(request->action, request->target);
    return result.ok ? QString() : result.error;
}

Layout::ActionResult KonveyorEffect::performAction(const Config::Action &action, std::optional<Layout::WindowId> target)
{
    if (action.name == QLatin1String("switch-preset-column-width") || action.name == QLatin1String("switch-preset-column-width-back")) {
        return cycleNonResizableWidth(action, target);
    }
    return changeEngine().perform(action, target);
}

Layout::ActionResult KonveyorEffect::cycleNonResizableWidth(const Config::Action &action, std::optional<Layout::WindowId> target)
{
    const std::optional<Layout::WindowId> id = target ? target : readEngine().focusedWindow();
    if (!id) {
        return changeEngine().perform(action, target);
    }
    KWin::Window *window = d->windows.windowOf(*id);
    const std::optional<Layout::WindowState> state = readEngine().windowState(*id);
    if (!window || !state) {
        return {false, QStringLiteral("window is no longer available")};
    }
    if (window->isResizable()) {
        return changeEngine().perform(action, target);
    }
    if (isFullscreen(*state)) {
        return {};
    }
    const Layout::WindowProperties properties = d->windows.propertiesOf(window);
    if (properties.appId.isEmpty()) {
        return {false, QStringLiteral("window has no application id")};
    }
    const bool forwards = action.name == QLatin1String("switch-preset-column-width");
    if (state->isForceResizableByRule && !isAtNativeWidthEdge(*state, forwards)) {
        return changeEngine().perform(action, target);
    }
    const bool enabled = !state->isForceResizableByRule;
    const auto saved = d->config.setForceResizable(properties.appId, enabled);
    if (!saved) {
        return {false, saved.error()};
    }
    notifyForceResizable(window, properties.appId, enabled);
    if (!enabled) {
        return {};
    }
    Config::Action presetAction = action;
    presetAction.properties.append({QStringLiteral("from-native"), QStringLiteral("true")});
    return changeEngine().perform(presetAction, target);
}

QJsonDocument KonveyorEffect::signalsJson() const
{
    QJsonArray windows;
    for (const Layout::WindowState &state : readEngine().windowStates()) {
        const Render::SignalFrame &frame = d->decorations.signalBus().frame(state.id);
        QJsonObject values;
        QJsonObject fired;
        for (std::size_t index = 0; index < Config::kSignalCount; ++index) {
            const auto signal = static_cast<Config::Signal>(index);
            values[Config::signalName(signal)] = frame.value(signal);
            fired[Config::signalName(signal)] = static_cast<double>(frame.fireCount(signal));
        }
        const KWin::Window *window = d->windows.windowOf(state.id);
        QJsonObject entry;
        entry[QStringLiteral("title")] = window ? window->caption() : QString();
        entry[QStringLiteral("values")] = values;
        entry[QStringLiteral("fired")] = fired;
        entry[QStringLiteral("x")] = frame.point.position.x();
        entry[QStringLiteral("y")] = frame.point.position.y();
        entry[QStringLiteral("directionX")] = frame.point.direction.x();
        entry[QStringLiteral("directionY")] = frame.point.direction.y();
        windows.append(entry);
    }
    QJsonObject object;
    object[QStringLiteral("observing")] = d->inputSignals->observing();
    object[QStringLiteral("windows")] = windows;
    return QJsonDocument(object);
}

QJsonDocument KonveyorEffect::lastBindJson() const
{
    QJsonObject object;
    object[QStringLiteral("count")] = static_cast<double>(d->bindCount);
    object[QStringLiteral("key")] = d->lastBindKey;
    object[QStringLiteral("action")] = d->lastBindAction;
    return QJsonDocument(object);
}

}
