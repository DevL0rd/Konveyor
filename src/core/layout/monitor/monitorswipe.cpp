#include "layout/monitor/monitor.h"

#include "layout/common/geometry.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Konveyor::Layout
{

namespace
{

constexpr double WorkspaceSwipeDistance = 300.0;

constexpr ElasticLimit WorkspaceSwipeResistance {0.5, 0.05};

}

void Monitor::beginWorkspaceSwipe(bool isTouchpad, bool continueMotion)
{
    WorkspaceSwipe gesture;
    gesture.centerIndex = m_activeWorkspaceIndex;
    gesture.startIndex = continueMotion ? visibleWorkspacePosition() : static_cast<double>(m_activeWorkspaceIndex);
    gesture.currentIndex = gesture.startIndex;
    gesture.isTouchpad = isTouchpad;
    m_transition = WorkspaceTransition::withSwipe(std::move(gesture));
}

std::optional<bool> Monitor::updateWorkspaceSwipe(double deltaY, Anim::Duration timestamp, bool isTouchpad)
{
    WorkspaceSwipe *gesture = m_transition ? m_transition->swipe() : nullptr;
    if (!gesture || gesture->isTouchpad != isTouchpad) {
        return std::nullopt;
    }
    const double totalHeight = swipeDistance(*gesture);
    gesture->tracker.push(deltaY, timestamp);

    const auto [min, max] = gesture->positionRange(m_workspaces.size());
    const double newIndex = WorkspaceSwipeResistance.clamp(min, max, gesture->startIndex + gesture->tracker.pos() / totalHeight);
    if (gesture->currentIndex == newIndex) {
        return false;
    }
    gesture->currentIndex = newIndex;
    return true;
}

bool Monitor::endWorkspaceSwipe(std::optional<bool> isTouchpad)
{
    WorkspaceSwipe *gesture = m_transition ? m_transition->swipe() : nullptr;
    if (!gesture || (isTouchpad && gesture->isTouchpad != *isTouchpad)) {
        return false;
    }
    const double totalHeight = swipeDistance(*gesture);
    gesture->tracker.push(0.0, m_clock.rawNow());

    const auto [min, max] = gesture->positionRange(m_workspaces.size());
    const double currentPos = gesture->tracker.pos() / totalHeight;
    const double projected = gesture->tracker.projectedPosition() / totalHeight;
    const auto newIndex = static_cast<std::size_t>(std::round(std::clamp(gesture->startIndex + projected, min, max)));
    const double velocity
        = gesture->tracker.velocity() / totalHeight * WorkspaceSwipeResistance.clampSlope(min, max, gesture->startIndex + currentPos);
    const double fromIndex = gesture->currentIndex;

    if (m_activeWorkspaceIndex != newIndex) {
        m_previousWorkspaceId = m_workspaces[m_activeWorkspaceIndex].id();
    }
    m_activeWorkspaceIndex = newIndex;
    m_transition = WorkspaceTransition::withAnimation(
        Anim::Animation(m_clock, fromIndex, static_cast<double>(newIndex), velocity, m_options->animations.workspaceSwitch), true);
    return true;
}

double Monitor::swipeDistance(const WorkspaceSwipe &gesture) const
{
    return gesture.isTouchpad ? WorkspaceSwipeDistance : workspaceHeightWithGap();
}

}
