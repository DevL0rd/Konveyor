#include "plugin/konveyoreffect_p.h"

#include <QMetaObject>

namespace Konveyor
{

namespace
{

KWin::Effect *kdeOverview()
{
    return KWin::effects->findEffect(QStringLiteral("overview"));
}

}

void KonveyorEffect::showKdeOverview(bool open)
{
    KWin::Effect *overview = kdeOverview();
    if (!overview) {
        qWarning() << "konveyor: KDE's Overview effect is not loaded, so the overview can't" << (open ? "open" : "close");
        return;
    }
    QMetaObject::invokeMethod(overview, open ? "activate" : "deactivate");
}

void KonveyorEffect::connectOverviewSync()
{
    connect(KWin::effects, &KWin::EffectsHandler::activeFullScreenEffectChanged, this, [this] {
        if (d->config.config().overview.enabled) {
            return;
        }
        const KWin::Effect *overview = kdeOverview();
        const bool shown = overview && KWin::effects->activeFullScreenEffect() == overview;
        if (readEngine().isOverviewOpen() != shown) {
            changeEngine().setOverviewOpen(shown);
        }
    });
}

void KonveyorEffect::startOverview()
{
    d->overview = std::make_unique<OverviewSystem>(OverviewHost {
        *this,
        d->gestures,
        d->windows,
        d->outputs,
        [this] -> const Layout::Engine & { return readEngine(); },
        [this] -> Layout::Engine & { return changeEngine(); },
        [this] -> const Config::Config & { return d->config.config(); },
        [this] { scheduleFlush(); },
        [this] { minimapClicked(); },
    });
    d->input->setOverviewKeys([this](KWin::KeyboardKeyEvent *event) { return d->overview->key(event); });
    d->gestureInput->setObserver(d->overview.get());
    connectOverviewLifecycle();
}

void KonveyorEffect::connectOverviewLifecycle()
{
    connect(&d->windows, &WindowRegistry::windowRemoved, this, [this](Layout::WindowId id) { d->overview->windowRemoved(id); });
    connect(&d->outputs, &OutputRegistry::outputRemoved, this, [this](const QString &name) { d->overview->outputRemoved(name); });
    connect(&d->desktops, &DesktopSync::aboutToSwitch, this, [this] { d->overview->transitions().desktopSwitching(); });
    connect(KWin::waylandServer(), &KWin::WaylandServer::lockStateChanged, this,
        [this] { d->overview->screenLocked(KWin::waylandServer()->isScreenLocked()); });
}

}
