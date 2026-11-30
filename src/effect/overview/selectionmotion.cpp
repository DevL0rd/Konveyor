#include "overview/selectionmotion.h"

#include <algorithm>

namespace Konveyor
{

SelectionMotion::SelectionMotion()
    : m_clock([this] { return m_now; })
{ }

void SelectionMotion::configure(const Config::Animations &animations, bool lifts, bool glide)
{
    m_clock.applyConfig(animations);
    m_params = animations.overviewHover;
    m_liftsAnimated = lifts;
    m_glideEnabled = glide;
    if (!glide) {
        m_glide.reset();
        m_from.reset();
    }
}

void SelectionMotion::setStill(bool still)
{
    m_still = still;
    if (!still) {
        return;
    }
    for (Spring &spring : m_lifts) {
        spring.motion.reset();
    }
    m_glide.reset();
    m_from.reset();
    settle();
}

void SelectionMotion::setTime(Anim::Duration now)
{
    m_now = now;
    m_clock.clear();
}

bool SelectionMotion::instant() const
{
    return m_still || !m_params.enabled || m_clock.skipsAnimations();
}

SelectionMotion::Spring SelectionMotion::springTo(const Spring &from, double target, bool animated) const
{
    const double value = from.value();
    if (!animated || instant() || (value == target && !from.running())) {
        return {std::nullopt, target};
    }
    const double velocity = from.motion ? from.motion->velocity() : 0.0;
    return {Anim::Animation(m_clock, value, target, velocity, m_params), target};
}

void SelectionMotion::select(std::optional<Layout::WindowId> selected)
{
    if (selected == m_selected) {
        return;
    }
    const std::optional<Layout::WindowId> previous = std::exchange(m_selected, selected);
    if (previous) {
        m_lifts.insert(*previous, springTo(m_lifts.value(*previous), 0.0, m_liftsAnimated));
    }
    if (selected) {
        m_lifts.insert(*selected, springTo(m_lifts.value(*selected), 1.0, m_liftsAnimated));
    }
    m_glide.reset();
    m_from.reset();
    if (m_glideEnabled && previous && selected && m_shown && !instant()) {
        m_from = m_shown;
        m_glide = springTo(Spring {}, 1.0, true);
    }
}

void SelectionMotion::reset()
{
    m_selected.reset();
    m_lifts.clear();
    m_glide.reset();
    m_from.reset();
    m_shown.reset();
}

void SelectionMotion::settle()
{
    for (auto it = m_lifts.begin(); it != m_lifts.end();) {
        if (it->running()) {
            ++it;
            continue;
        }
        it->motion.reset();
        it = it->target == 0.0 ? m_lifts.erase(it) : std::next(it);
    }
    if (m_glide && !m_glide->running()) {
        m_glide.reset();
        m_from.reset();
    }
}

double SelectionMotion::lift(Layout::WindowId id) const
{
    const auto found = m_lifts.constFind(id);
    return found == m_lifts.constEnd() ? 0.0 : std::max(0.0, found->value());
}

QList<Layout::WindowId> SelectionMotion::lifted() const
{
    return m_lifts.keys();
}

bool SelectionMotion::lifting(Layout::WindowId id) const
{
    const auto found = m_lifts.constFind(id);
    return found != m_lifts.constEnd() && found->running();
}

std::optional<double> SelectionMotion::glide() const
{
    if (!m_glide || !m_from) {
        return std::nullopt;
    }
    return m_glide->value();
}

bool SelectionMotion::moving() const
{
    return (m_glide && m_glide->running()) || std::ranges::any_of(m_lifts, [](const Spring &spring) { return spring.running(); });
}

}
