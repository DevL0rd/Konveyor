#pragma once

#include <effect/effectwindow.h>

#include <QHash>
#include <QObject>
#include <QSet>

#include <map>

namespace Konveyor
{

enum class HoldOwner
{
    Overview,
    Minimap,
    Transition
};

class VisibilityHolds final : public QObject
{
public:
    VisibilityHolds();
    ~VisibilityHolds() override;

    void set(HoldOwner owner, const QSet<KWin::EffectWindow *> &windows);
    void release(HoldOwner owner);
    void releaseAll();
    bool isHeld(KWin::EffectWindow *window) const;
    bool isEmpty() const;

private:
    void forget(KWin::EffectWindow *window);

    std::map<HoldOwner, QHash<KWin::EffectWindow *, KWin::EffectWindowVisibleRef>> m_holds;
};

}
