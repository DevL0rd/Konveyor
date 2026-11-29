#include "layout/monitor/workspacetransition.h"

#include "layout/common/geometry.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Konveyor::Layout
{

WorkspaceTransition WorkspaceTransition::withAnimation(Anim::Animation animation, bool isGesture)
{
    WorkspaceTransition result;
    result.m_isGesture = isGesture;
    result.m_animation = std::move(animation);
    return result;
}

WorkspaceTransition WorkspaceTransition::withSwipe(WorkspaceSwipe gesture)
{
    WorkspaceTransition result;
    result.m_isGesture = true;
    result.m_swipe = std::move(gesture);
    return result;
}

double WorkspaceTransition::currentIndex() const
{
    if (m_swipe) {
        return m_swipe->currentIndex;
    }
    return m_animation ? m_animation->value() : 0.0;
}

double WorkspaceTransition::targetIndex() const
{
    if (m_swipe) {
        return m_swipe->currentIndex;
    }
    return m_animation ? m_animation->to() : 0.0;
}

bool WorkspaceTransition::isAnimating() const
{
    return !m_swipe && m_animation.has_value();
}

bool WorkspaceTransition::isRunning() const
{
    return m_swipe.has_value() || (m_animation && !m_animation->isFinished());
}

void WorkspaceTransition::offset(int delta)
{
    if (!m_swipe) {
        if (m_animation) {
            m_animation->offset(delta);
        }
        return;
    }
    if (delta >= 0) {
        m_swipe->centerIndex += static_cast<std::size_t>(delta);
    } else {
        m_swipe->centerIndex -= static_cast<std::size_t>(-delta);
    }
    m_swipe->startIndex += delta;
    m_swipe->currentIndex += delta;
}

std::pair<double, double> WorkspaceSwipe::positionRange(std::size_t workspaceCount) const
{
    const auto last = static_cast<double>(workspaceCount - 1);
    const double min = centerIndex > 0 ? static_cast<double>(centerIndex - 1) : 0.0;
    return {min, std::min(static_cast<double>(centerIndex + 1), last)};
}

}
