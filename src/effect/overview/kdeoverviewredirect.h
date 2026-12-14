#pragma once

#include <effect/effecttogglablestate.h>
#include <effect/globals.h>

#include <KConfigWatcher>

#include <QAction>
#include <QHash>
#include <QKeyCombination>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QSet>

#include <functional>
#include <memory>

namespace KWin
{
class Effect;
}

namespace Konveyor
{

struct KdeRedirectHooks
{
    std::function<void()> toggle;
    std::function<bool(KWin::ElectricBorder)> hostReserves;
    std::function<void()> effectsChanged;
};

class KdeOverviewRedirect : public QObject
{
    Q_OBJECT

public:
    KdeOverviewRedirect(KWin::Effect &host, KdeRedirectHooks hooks, QObject *parent = nullptr);
    ~KdeOverviewRedirect() override;

    void setEnabled(bool enabled);
    void refreshEdges();
    void abandon();
    bool borderActivated(KWin::ElectricBorder border);
    bool togglesWith(const QKeyCombination &combination) const;

private Q_SLOTS:
    void onEffectLoaded(KWin::Effect *effect, const QString &name);
    void onEffectsChanged();

private:
    void watch(KWin::Effect *effect, const QString &name);
    void bind();
    void unbind();
    void takeEdges();
    void giveEdges();
    void takeTouchBorders(const QList<int> &configured);
    void takeElectricBorders(const QList<int> &configured);
    void statusChanged(KWin::EffectTogglableState::Status status);
    void gestureProgressChanged();

    KWin::Effect &m_host;
    KdeRedirectHooks m_hooks;
    QPointer<KWin::Effect> m_overview;
    QPointer<KWin::EffectTogglableState> m_state;
    QList<QMetaObject::Connection> m_connections;
    QMetaObject::Connection m_loaderConnection;
    QHash<QString, QMetaObject::Connection> m_watches;
    KConfigWatcher::Ptr m_watcher;
    std::unique_ptr<QAction> m_touchAction;
    QSet<int> m_taken;
    QSet<int> m_reserved;
    QSet<int> m_touchTaken;
    bool m_enabled = false;
    bool m_redirecting = false;
    bool m_gestureTaken = false;
    bool m_reportedMissing = false;
};

}
