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

bool KonveyorEffect::hintKeyTaken(QChar letter) const
{
    static const QStringList guarded {QStringLiteral("toggle-overview"), QStringLiteral("open-overview"), QStringLiteral("close-overview"),
        QStringLiteral("focus-workspace")};
    const bool bound = std::ranges::any_of(d->shortcuts.binds(), [letter](const Config::Bind &bind) {
        return bind.trigger == Config::BindTrigger::Key && bind.resolvedModifiers == Config::BindModifiers(Config::BindModifier::Super)
            && bind.keysym == letter.unicode() && guarded.contains(bind.action.name);
    });
    const Qt::Key key = static_cast<Qt::Key>(Qt::Key_A + (letter.unicode() - u'a'));
    return bound || d->overview->magnifier().kdeOverviewKey(QKeyCombination(Qt::MetaModifier, key));
}

std::optional<Config::Action> KonveyorEffect::keyAction(const KWin::KeyboardKeyEvent &event) const
{
    const KWin::Xkb *xkb = KWin::input()->keyboard()->xkb();
    return d->shortcuts.keyAction(
        event.nativeScanCode + 8, bindModifiersOf(event.modifiersRelevantForGlobalShortcuts), xkb->keymap(), xkb->currentLayout());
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
        [this](QChar letter) { return hintKeyTaken(letter); },
        [this](const KWin::KeyboardKeyEvent &event) { return keyAction(event); },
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
    connect(&d->decorations.battery(), &BatteryMonitor::onBatteryChanged, this,
        [this](bool onBattery) { d->overview->setOnBattery(onBattery); });
}

}
