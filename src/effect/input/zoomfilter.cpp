#include "input/zoomfilter.h"

#include <core/inputdevice.h>
#include <input_event.h>

namespace Konveyor
{

namespace
{

constexpr Qt::KeyboardModifiers ZoomModifiers = Qt::MetaModifier | Qt::ControlModifier;
constexpr double NotchUnits = 120.0;
constexpr double DeltaPerNotch = 15.0;

double notchUnitsOf(const KWin::PointerAxisEvent &event)
{
    return event.deltaV120 != 0 ? event.deltaV120 : event.delta * (NotchUnits / DeltaPerNotch);
}

}

std::optional<ZoomAxis> ZoomFilter::decode(const KWin::PointerAxisEvent &event)
{
    if (event.orientation != Qt::Vertical) {
        return std::nullopt;
    }
    const bool zoomKeys = event.modifiersRelevantForGlobalShortcuts == ZoomModifiers;
    if (event.source == KWin::PointerAxisSource::Wheel || event.source == KWin::PointerAxisSource::Unknown) {
        if (!zoomKeys || (event.deltaV120 == 0 && event.delta == 0.0)) {
            return std::nullopt;
        }
        return ZoomAxis {ZoomAxis::Kind::Notch, -notchUnitsOf(event), event.position};
    }
    if (event.source != KWin::PointerAxisSource::Finger) {
        return std::nullopt;
    }
    if (m_scrolling) {
        if (event.delta == 0.0) {
            m_scrolling = false;
            return ZoomAxis {ZoomAxis::Kind::ScrollEnd, 0.0, event.position};
        }
        return ZoomAxis {ZoomAxis::Kind::Scroll, event.delta, event.position};
    }
    if (!zoomKeys || event.delta == 0.0) {
        return std::nullopt;
    }
    m_scrolling = true;
    return ZoomAxis {ZoomAxis::Kind::ScrollBegin, event.delta, event.position};
}

void ZoomFilter::reset()
{
    m_scrolling = false;
}

}
