#include "overview/kdeoverviewredirect.h"

#include "config/log.h"

#include <effect/effect.h>
#include <effect/effecthandler.h>
#include <effect/effecttogglablestate.h>
#include <effect/quickeffect.h>

#include <KConfigGroup>
#include <KGlobalAccel>
#include <KSharedConfig>

#include <algorithm>
#include <array>

namespace Konveyor
{

namespace
{

constexpr QLatin1StringView OverviewStateName("Overview");
constexpr QLatin1StringView OverviewGroup("Effect-overview");
constexpr std::array WatchedEffects {QLatin1StringView("overview"), QLatin1StringView("zoom")};

QList<int> configuredBorders(const char *key)
{
    const KSharedConfigPtr config = KSharedConfig::openConfig(QStringLiteral("kwinrc"));
    config->reparseConfiguration();
    QList<int> borders = config->group(QString(OverviewGroup)).readEntry(key, QList<int>());
    borders.removeIf([](int border) { return border < KWin::ElectricTop || border >= KWin::ELECTRIC_COUNT; });
    return borders;
}

}

KdeOverviewRedirect::KdeOverviewRedirect(KWin::Effect &host, KdeRedirectHooks hooks, QObject *parent)
    : QObject(parent)
    , m_host(host)
    , m_hooks(std::move(hooks))
    , m_touchAction(std::make_unique<QAction>())
{
    connect(m_touchAction.get(), &QAction::triggered, this, [this] { m_hooks.toggle(); });
    for (QObject *child : KWin::effects->children()) {
        if (child->inherits("KWin::AbstractEffectLoader")) {
            m_loaderConnection
                = connect(child, SIGNAL(effectLoaded(KWin::Effect *, QString)), this, SLOT(onEffectLoaded(KWin::Effect *, QString)));
        }
    }
    if (!m_loaderConnection) {
        qCCritical(lcKonveyor) << "konveyor: KWin has no effect loader with an effectLoaded signal, so KDE's Overview and Zoom being "
                                  "loaded again is not followed";
    }
    for (const QLatin1StringView name : WatchedEffects) {
        if (KWin::Effect *effect = KWin::effects->findEffect(name)) {
            watch(effect, name);
        }
    }
}

void KdeOverviewRedirect::watch(KWin::Effect *effect, const QString &name)
{
    m_watches.insert(name, connect(effect, &QObject::destroyed, this, &KdeOverviewRedirect::onEffectsChanged, Qt::QueuedConnection));
}

void KdeOverviewRedirect::onEffectLoaded(KWin::Effect *effect, const QString &name)
{
    if (std::ranges::find(WatchedEffects, name) != WatchedEffects.cend()) {
        watch(effect, name);
        onEffectsChanged();
    }
}

bool KdeOverviewRedirect::togglesWith(const QKeyCombination &combination) const
{
    if (!m_enabled || !m_state || !m_state->toggleAction()) {
        return false;
    }
    const QList<QKeySequence> shortcuts = KGlobalAccel::self()->shortcut(m_state->toggleAction());
    return std::ranges::any_of(
        shortcuts, [&combination](const QKeySequence &shortcut) { return shortcut.count() == 1 && shortcut[0] == combination; });
}

void KdeOverviewRedirect::onEffectsChanged()
{
    m_hooks.effectsChanged();
    if (m_enabled && (!m_overview || m_overview != KWin::effects->findEffect(QStringLiteral("overview")))) {
        unbind();
        bind();
    }
}

KdeOverviewRedirect::~KdeOverviewRedirect()
{
    setEnabled(false);
}

void KdeOverviewRedirect::setEnabled(bool enabled)
{
    if (enabled == m_enabled) {
        return;
    }
    m_enabled = enabled;
    if (!enabled) {
        unbind();
        m_watcher.reset();
        return;
    }
    m_watcher = KConfigWatcher::create(KSharedConfig::openConfig(QStringLiteral("kwinrc")));
    connect(m_watcher.data(), &KConfigWatcher::configChanged, this, [this](const KConfigGroup &group) {
        if (group.name() == OverviewGroup) {
            refreshEdges();
        }
    });
    bind();
}

void KdeOverviewRedirect::abandon()
{
    m_enabled = false;
    for (const QMetaObject::Connection &connection : std::as_const(m_connections)) {
        disconnect(connection);
    }
    m_connections.clear();
    disconnect(m_loaderConnection);
    for (const QMetaObject::Connection &connection : std::as_const(m_watches)) {
        disconnect(connection);
    }
    m_watches.clear();
    m_watcher.reset();
    m_state.clear();
    m_overview.clear();
    m_reserved.clear();
    m_taken.clear();
    m_touchTaken.clear();
}

void KdeOverviewRedirect::bind()
{
    m_overview = KWin::effects->findEffect(QStringLiteral("overview"));
    if (!m_overview) {
        if (!std::exchange(m_reportedMissing, true)) {
            qCInfo(lcKonveyor) << "konveyor: KDE's Overview effect is not loaded, so only Konveyor's own overview entries exist";
        }
        return;
    }
    m_reportedMissing = false;
    const QList<KWin::EffectTogglableState *> states = m_overview->findChildren<KWin::EffectTogglableState *>();
    for (KWin::EffectTogglableState *state : states) {
        if (state->toggleAction() && state->toggleAction()->objectName() == OverviewStateName) {
            m_state = state;
            break;
        }
    }
    if (!m_state) {
        qCCritical(lcKonveyor) << "konveyor: KDE's Overview effect has no state named" << OverviewStateName
                               << "so its entries cannot be redirected";
        return;
    }
    m_connections.append(connect(m_state, &KWin::EffectTogglableState::statusChanged, this, &KdeOverviewRedirect::statusChanged));
    m_connections.append(connect(m_state, &KWin::EffectTogglableState::inProgressChanged, this, [this] { gestureProgressChanged(); }));
    takeEdges();
}

void KdeOverviewRedirect::unbind()
{
    giveEdges();
    for (const QMetaObject::Connection &connection : std::as_const(m_connections)) {
        disconnect(connection);
    }
    m_connections.clear();
    m_state.clear();
    m_overview.clear();
    m_gestureTaken = false;
}

void KdeOverviewRedirect::refreshEdges()
{
    if (m_enabled && m_overview && m_state) {
        takeEdges();
    }
}

void KdeOverviewRedirect::takeEdges()
{
    const QList<int> borders = configuredBorders("BorderActivate");
    takeElectricBorders(borders);
    takeTouchBorders(configuredBorders("TouchBorderActivate"));
}

void KdeOverviewRedirect::takeElectricBorders(const QList<int> &configured)
{
    const QSet<int> wanted(configured.cbegin(), configured.cend());
    for (const int border : std::as_const(m_reserved)) {
        if (!wanted.contains(border)) {
            KWin::effects->unreserveElectricBorder(KWin::ElectricBorder(border), &m_host);
        }
    }
    m_reserved.intersect(wanted);
    m_taken.intersect(wanted);
    for (const int border : wanted) {
        const KWin::ElectricBorder electric = KWin::ElectricBorder(border);
        KWin::effects->unreserveElectricBorder(electric, m_overview);
        m_taken.insert(border);
        if (m_hooks.hostReserves(electric)) {
            if (m_reserved.remove(border)) {
                KWin::effects->unreserveElectricBorder(electric, &m_host);
            }
            continue;
        }
        if (m_reserved.contains(border)) {
            continue;
        }
        KWin::effects->reserveElectricBorder(electric, &m_host);
        m_reserved.insert(border);
    }
}

void KdeOverviewRedirect::takeTouchBorders(const QList<int> &configured)
{
    const QSet<int> wanted(configured.cbegin(), configured.cend());
    for (const int border : std::as_const(m_touchTaken)) {
        if (!wanted.contains(border)) {
            KWin::effects->unregisterTouchBorder(KWin::ElectricBorder(border), m_touchAction.get());
        }
    }
    for (const int border : wanted) {
        if (m_touchTaken.contains(border)) {
            continue;
        }
        KWin::effects->unregisterTouchBorder(KWin::ElectricBorder(border), m_state->toggleAction());
        KWin::effects->registerTouchBorder(KWin::ElectricBorder(border), m_touchAction.get());
    }
    m_touchTaken = wanted;
}

void KdeOverviewRedirect::giveEdges()
{
    for (const int border : std::as_const(m_reserved)) {
        KWin::effects->unreserveElectricBorder(KWin::ElectricBorder(border), &m_host);
    }
    if (m_overview) {
        for (const int border : std::as_const(m_taken)) {
            KWin::effects->reserveElectricBorder(KWin::ElectricBorder(border), m_overview);
        }
    }
    for (const int border : std::as_const(m_touchTaken)) {
        KWin::effects->unregisterTouchBorder(KWin::ElectricBorder(border), m_touchAction.get());
        if (m_state) {
            KWin::effects->registerTouchBorder(KWin::ElectricBorder(border), m_state->toggleAction());
        }
    }
    m_reserved.clear();
    m_taken.clear();
    m_touchTaken.clear();
}

bool KdeOverviewRedirect::borderActivated(KWin::ElectricBorder border)
{
    if (!m_reserved.contains(border)) {
        return false;
    }
    QMetaObject::invokeMethod(this, &KdeOverviewRedirect::refreshEdges, Qt::QueuedConnection);
    if (!configuredBorders("BorderActivate").contains(border)) {
        return false;
    }
    m_hooks.toggle();
    return true;
}

void KdeOverviewRedirect::gestureProgressChanged()
{
    if (m_state && !m_state->inProgress()) {
        m_gestureTaken = false;
    }
}

void KdeOverviewRedirect::statusChanged(KWin::EffectTogglableState::Status status)
{
    using Status = KWin::EffectTogglableState::Status;
    if (m_redirecting || !m_state || (status != Status::Active && status != Status::Activating) || m_state->status() != status) {
        return;
    }
    m_redirecting = true;
    m_state->deactivate();
    if (auto *scene = qobject_cast<KWin::QuickSceneEffect *>(m_overview.data())) {
        scene->setRunning(false);
    }
    m_redirecting = false;
    const bool repeatedGestureUpdate = status == Status::Activating && m_gestureTaken;
    m_gestureTaken = m_gestureTaken || status == Status::Activating;
    if (!repeatedGestureUpdate) {
        m_hooks.toggle();
    }
    QMetaObject::invokeMethod(this, &KdeOverviewRedirect::refreshEdges, Qt::QueuedConnection);
}
}
