#include "overview/visibilityholds.h"

#include <effect/effecthandler.h>

#include <iterator>

namespace Konveyor
{

VisibilityHolds::VisibilityHolds()
{
    connect(KWin::effects, &KWin::EffectsHandler::windowClosed, this, &VisibilityHolds::forget);
    connect(KWin::effects, &KWin::EffectsHandler::windowDeleted, this, &VisibilityHolds::forget);
}

VisibilityHolds::~VisibilityHolds() = default;

void VisibilityHolds::set(HoldOwner owner, const QSet<KWin::EffectWindow *> &windows)
{
    QHash<KWin::EffectWindow *, KWin::EffectWindowVisibleRef> &held = m_holds[owner];
    for (auto it = held.begin(); it != held.end();) {
        it = windows.contains(it.key()) ? std::next(it) : held.erase(it);
    }
    for (KWin::EffectWindow *window : windows) {
        if (!held.contains(window)) {
            held.insert(window, KWin::EffectWindowVisibleRef(window, KWin::EffectWindow::PAINT_DISABLED_BY_DESKTOP));
        }
    }
    if (held.isEmpty()) {
        m_holds.erase(owner);
    }
}

void VisibilityHolds::release(HoldOwner owner)
{
    m_holds.erase(owner);
}

void VisibilityHolds::releaseAll()
{
    m_holds.clear();
}

bool VisibilityHolds::isHeld(KWin::EffectWindow *window) const
{
    for (const auto &[owner, held] : m_holds) {
        if (held.contains(window)) {
            return true;
        }
    }
    return false;
}

bool VisibilityHolds::isEmpty() const
{
    return m_holds.empty();
}

void VisibilityHolds::forget(KWin::EffectWindow *window)
{
    for (auto it = m_holds.begin(); it != m_holds.end();) {
        it->second.remove(window);
        it = it->second.isEmpty() ? m_holds.erase(it) : std::next(it);
    }
}

}
