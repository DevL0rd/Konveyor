#pragma once

#include <effect/effect.h>

#include <set>

namespace Konveyor
{

enum class ClaimOwner
{
    Zoom,
    Transition
};

class FullscreenClaim
{
public:
    bool acquire(KWin::Effect &effect, ClaimOwner owner);
    void release(KWin::Effect &effect, ClaimOwner owner);
    void forget(ClaimOwner owner);
    bool held(ClaimOwner owner) const;

private:
    std::set<ClaimOwner> m_owners;
};

}
