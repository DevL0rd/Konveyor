#include "plugin/konveyoreffect_p.h"

#include "config/log.h"
#include "layout/engine/savedlayout.h"

#include <QDBusConnection>

namespace Konveyor
{

void KonveyorEffect::startLayoutRestore()
{
    d->layoutSaveTimer.setSingleShot(true);
    d->layoutSaveTimer.setInterval(layoutSaveDelayMs);
    connect(&d->layoutSaveTimer, &QTimer::timeout, this, &KonveyorEffect::saveLayout);
    watchForSessionEnd();
    if (d->handoff.wasGiven() || !d->config.config().layout.restoreWindowsAtLogin) {
        return;
    }
    const Layout::SavedLayout layout = Layout::savedLayoutFromJson(d->layoutFile.load());
    if (!layout.windows.isEmpty()) {
        Layout::LayoutSession::restore(changeEngine(), layout);
    }
}

void KonveyorEffect::watchForSessionEnd()
{
    d->logoutWatcher.setConnection(QDBusConnection::sessionBus());
    d->logoutWatcher.setWatchMode(QDBusServiceWatcher::WatchForRegistration);
    d->logoutWatcher.addWatchedService(QStringLiteral("org.kde.Shutdown"));
    connect(&d->logoutWatcher, &QDBusServiceWatcher::serviceRegistered, this, [this] { sessionIsEnding(); });
    connect(KWin::effects, &KWin::EffectsHandler::sessionStateChanged, this, [this] {
        if (KWin::effects->sessionState() != KWin::SessionState::Normal) {
            sessionIsEnding();
        }
    });
    QDBusConnection::systemBus().connect(QStringLiteral("org.freedesktop.login1"), QStringLiteral("/org/freedesktop/login1"),
        QStringLiteral("org.freedesktop.login1.Manager"), QStringLiteral("PrepareForShutdown"), this, SLOT(systemShuttingDown(bool)));
}

void KonveyorEffect::systemShuttingDown(bool starting)
{
    if (starting) {
        sessionIsEnding();
    }
}

void KonveyorEffect::sessionIsEnding()
{
    if (!d->sessionEnding) {
        qCInfo(lcKonveyor) << "konveyor: the session is ending; keeping the saved layout as it is";
    }
    d->sessionEnding = true;
}

void KonveyorEffect::sessionContinues()
{
    if (d->sessionEnding) {
        qCInfo(lcKonveyor) << "konveyor: the session goes on; saving the layout again";
    }
    d->sessionEnding = false;
}

void KonveyorEffect::sessionContinuesWith(const KWin::Window *window)
{
    if (!window->isDialog() && !window->transientFor()) {
        sessionContinues();
    }
}

bool KonveyorEffect::restoreFromLastSession(Layout::WindowId id, KWin::Window *window)
{
    if (d->windows.isAdopting()
        || !Layout::LayoutSession::addWindow(changeEngine(), id, d->windows.propertiesOf(window), outputNameOf(window))) {
        return false;
    }
    showOnAllDesktopsByRule(id, window);
    return true;
}

void KonveyorEffect::scheduleLayoutSave()
{
    if (d->config.config().layout.restoreWindowsAtLogin && !d->layoutSaveTimer.isActive()) {
        d->layoutSaveTimer.start();
    }
}

void KonveyorEffect::saveLayout()
{
    if (d->sessionEnding || KWin::kwinApp()->isTerminating() || !d->config.config().layout.restoreWindowsAtLogin) {
        return;
    }
    if (Layout::LayoutSession::isRestoring(readEngine())) {
        d->layoutSaveTimer.start();
        return;
    }
    const QJsonObject json = Layout::savedLayoutToJson(Layout::LayoutSession::capture(readEngine()));
    if (json != d->savedLayout) {
        d->savedLayout = json;
        d->layoutFile.save(json);
    }
}

void KonveyorEffect::applyLayoutRestoreSetting(bool enabled)
{
    if (d->restoresWindows && !enabled) {
        d->layoutFile.remove();
        d->savedLayout = {};
    }
    d->restoresWindows = enabled;
}

}
