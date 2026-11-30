#include "plugin/konveyoreffect_p.h"

#include "overview/zoomcontroller.h"

#include <keyboard_input.h>
#include <xkb.h>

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

bool KonveyorEffect::overviewShown() const
{
    const KWin::Effect *overview = kdeOverview();
    return d->overview->isShown() || (overview && KWin::effects->activeFullScreenEffect() == overview);
}

void KonveyorEffect::requestOverview(Layout::OverviewRequest request)
{
    if (d->config.config().overview.enabled) {
        d->overview->requestOverview(request);
        return;
    }
    KWin::Effect *overview = kdeOverview();
    if (!overview) {
        qWarning() << "konveyor: KDE's Overview effect is not loaded, so the overview request is dropped";
        return;
    }
    const bool shown = KWin::effects->activeFullScreenEffect() == overview;
    const bool open = request == Layout::OverviewRequest::Toggle ? !shown : request == Layout::OverviewRequest::Open;
    if (open != shown) {
        QMetaObject::invokeMethod(overview, open ? "activate" : "deactivate");
    }
}

bool KonveyorEffect::togglesOverview(const KWin::KeyboardKeyEvent &event) const
{
    const KWin::Xkb *xkb = KWin::input()->keyboard()->xkb();
    return d->shortcuts.togglesOverview(
               event.nativeScanCode + 8, bindModifiersOf(event.modifiersRelevantForGlobalShortcuts), xkb->keymap(), xkb->currentLayout())
        || d->overview->magnifier().kdeOverviewKey(QKeyCombination(event.modifiersRelevantForGlobalShortcuts, event.key));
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
        [this](const KWin::KeyboardKeyEvent &event) { return togglesOverview(event); },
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
