#pragma once

#include "overview/visibilityholds.h"

#include <QHash>
#include <QMetaObject>
#include <QObject>
#include <QRectF>

#include <map>

namespace KWin
{
class EffectWindow;
}

namespace Konveyor
{

class DamageHooks final : public QObject
{
public:
    DamageHooks();
    ~DamageHooks() override;

    void set(HoldOwner owner, const QHash<KWin::EffectWindow *, QRectF> &painted);
    void release(HoldOwner owner);
    void releaseAll();
    bool isEmpty() const;

private:
    void damaged(KWin::EffectWindow *window);
    void forget(KWin::EffectWindow *window);
    void reconnect();

    std::map<HoldOwner, QHash<KWin::EffectWindow *, QRectF>> m_painted;
    QHash<KWin::EffectWindow *, QMetaObject::Connection> m_connections;
};

}
