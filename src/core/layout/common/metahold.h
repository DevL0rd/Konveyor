#pragma once

#include "anim/duration.h"

#include <optional>

namespace Konveyor::Layout
{

struct MetaHoldOptions
{
    std::optional<Anim::Duration> minimapDelay;
    std::optional<Anim::Duration> peekDelay;
};

struct MetaHoldStep
{
    bool arm = false;
    bool disarm = false;
    bool showMinimap = false;
    bool hideMinimap = false;
    bool beginPeek = false;
    bool endPeek = false;
    bool swallowRelease = false;
    bool operator==(const MetaHoldStep &) const = default;
};

class MetaHold
{
public:
    void setOptions(const MetaHoldOptions &options) { m_options = options; }
    std::optional<Anim::Duration> nextDelay() const;

    MetaHoldStep metaPressed(bool alone);
    MetaHoldStep otherKeyPressed();
    MetaHoldStep pointerUsed();
    MetaHoldStep delayPassed(bool allowed);
    MetaHoldStep metaReleased(bool dragging);
    MetaHoldStep dragEnded();
    MetaHoldStep reset();
    bool isMinimapShown() const;
    bool isPeeking() const;

private:
    enum class Phase
    {
        Idle,
        Armed,
        Shown,
        Peeking,
        AwaitingDrop
    };

    MetaHoldStep cancelPeek();

    MetaHoldOptions m_options;
    Phase m_phase = Phase::Idle;
    bool m_minimapStagePassed = false;
    bool m_peekCancelled = false;
};

}
