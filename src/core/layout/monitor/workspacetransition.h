#pragma once

#include "layout/common/velocitytracker.h"

#include "anim/animation.h"

#include <cstddef>
#include <optional>
#include <utility>

namespace Konveyor::Layout
{

struct WorkspaceSwipe
{
    std::size_t centerIndex = 0;
    double startIndex = 0;
    double currentIndex = 0;
    VelocityTracker tracker;
    bool isTouchpad = false;

    std::pair<double, double> positionRange(std::size_t workspaceCount) const;
};

class WorkspaceTransition
{
public:
    double currentIndex() const;
    double targetIndex() const;
    void offset(int delta);
    bool isAnimating() const;
    bool isRunning() const;
    bool isGesture() const { return m_isGesture; }
    WorkspaceSwipe *swipe() { return m_swipe ? &*m_swipe : nullptr; }
    Anim::Animation *animation() { return m_animation ? &*m_animation : nullptr; }

    static WorkspaceTransition withAnimation(Anim::Animation animation, bool isGesture = false);
    static WorkspaceTransition withSwipe(WorkspaceSwipe gesture);

private:
    bool m_isGesture = false;
    std::optional<Anim::Animation> m_animation;
    std::optional<WorkspaceSwipe> m_swipe;
};

}
