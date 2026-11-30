#include "layout/common/metahold.h"

#include <algorithm>
#include <utility>

namespace Konveyor::Layout
{

std::optional<Anim::Duration> MetaHold::nextDelay() const
{
    const bool minimapPending = m_options.minimapDelay && !m_minimapStagePassed;
    if (m_phase == Phase::Armed) {
        if (minimapPending) {
            return m_options.minimapDelay;
        }
        return m_options.peekDelay;
    }
    if (m_phase == Phase::Shown && m_options.peekDelay && !m_peekCancelled) {
        const Anim::Duration shown = m_options.minimapDelay.value_or(Anim::Duration::zero());
        return std::max(Anim::Duration::zero(), *m_options.peekDelay - shown);
    }
    return std::nullopt;
}

MetaHoldStep MetaHold::metaPressed(bool alone)
{
    if (m_phase == Phase::AwaitingDrop) {
        m_phase = Phase::Peeking;
        return {.showMinimap = m_options.minimapDelay.has_value()};
    }
    if (m_phase == Phase::Idle && (m_options.minimapDelay || (alone && m_options.peekDelay))) {
        m_phase = Phase::Armed;
        m_minimapStagePassed = false;
        m_peekCancelled = !alone;
        return {.arm = true};
    }
    if (m_phase == Phase::Armed && !alone) {
        return cancelPeek();
    }
    return {};
}

MetaHoldStep MetaHold::cancelPeek()
{
    m_peekCancelled = true;
    if (m_options.minimapDelay) {
        return {};
    }
    m_phase = Phase::Idle;
    return {.disarm = true};
}

MetaHoldStep MetaHold::otherKeyPressed()
{
    if (m_phase == Phase::Armed) {
        return cancelPeek();
    }
    if (m_phase == Phase::Peeking) {
        m_phase = m_options.minimapDelay ? Phase::Shown : Phase::Idle;
        return {.endPeek = true};
    }
    return {};
}

MetaHoldStep MetaHold::pointerUsed()
{
    if (m_phase != Phase::Armed) {
        return {};
    }
    return cancelPeek();
}

MetaHoldStep MetaHold::delayPassed(bool allowed)
{
    const bool minimapStage = m_phase == Phase::Armed && m_options.minimapDelay && !m_minimapStagePassed;
    if (minimapStage) {
        if (!allowed) {
            m_phase = Phase::Idle;
            return {};
        }
        m_minimapStagePassed = true;
        m_phase = Phase::Shown;
        return {.showMinimap = true};
    }
    if (m_phase == Phase::Armed || m_phase == Phase::Shown) {
        if (!allowed) {
            m_phase = m_phase == Phase::Armed ? Phase::Idle : m_phase;
            return {};
        }
        m_phase = Phase::Peeking;
        return {.beginPeek = true};
    }
    return {};
}

MetaHoldStep MetaHold::metaReleased(bool dragging)
{
    switch (m_phase) {
    case Phase::Armed:
        m_phase = Phase::Idle;
        return {.disarm = true};
    case Phase::Shown:
        m_phase = Phase::Idle;
        return {.hideMinimap = true, .swallowRelease = true};
    case Phase::Peeking:
        m_phase = dragging ? Phase::AwaitingDrop : Phase::Idle;
        return {.hideMinimap = m_options.minimapDelay.has_value(), .endPeek = !dragging, .swallowRelease = true};
    case Phase::Idle:
    case Phase::AwaitingDrop:
        return {};
    }
    return {};
}

MetaHoldStep MetaHold::dragEnded()
{
    if (m_phase != Phase::AwaitingDrop) {
        return {};
    }
    m_phase = Phase::Idle;
    return {.endPeek = true};
}

MetaHoldStep MetaHold::reset()
{
    const Phase was = std::exchange(m_phase, Phase::Idle);
    switch (was) {
    case Phase::Armed:
        return {.disarm = true};
    case Phase::Shown:
        return {.hideMinimap = true};
    case Phase::Peeking:
        return {.hideMinimap = m_options.minimapDelay.has_value(), .endPeek = true};
    case Phase::AwaitingDrop:
        return {.endPeek = true};
    case Phase::Idle:
        return {};
    }
    return {};
}

bool MetaHold::isMinimapShown() const
{
    return m_options.minimapDelay && (m_phase == Phase::Shown || m_phase == Phase::Peeking);
}

bool MetaHold::isPeeking() const
{
    return m_phase == Phase::Peeking || m_phase == Phase::AwaitingDrop;
}

}
