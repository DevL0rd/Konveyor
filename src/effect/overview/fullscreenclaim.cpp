#include "overview/fullscreenclaim.h"

#include <effect/effecthandler.h>

namespace Konveyor
{

bool FullscreenClaim::acquire(KWin::Effect &effect, ClaimOwner owner)
{
    const KWin::Effect *active = KWin::effects->activeFullScreenEffect();
    if (active && active != &effect) {
        return false;
    }
    if (!active) {
        KWin::effects->setActiveFullScreenEffect(&effect);
    }
    m_owners.insert(owner);
    return true;
}

void FullscreenClaim::release(KWin::Effect &effect, ClaimOwner owner)
{
    if (m_owners.erase(owner) == 0 || !m_owners.empty()) {
        return;
    }
    if (KWin::effects->activeFullScreenEffect() == &effect) {
        KWin::effects->setActiveFullScreenEffect(nullptr);
    }
}

void FullscreenClaim::forget(ClaimOwner owner)
{
    m_owners.erase(owner);
}

bool FullscreenClaim::held(ClaimOwner owner) const
{
    return m_owners.contains(owner);
}

}
