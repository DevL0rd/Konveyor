#pragma once

#include "layout/common/metahold.h"

namespace MetaHoldTest
{

inline Konveyor::Layout::MetaHold hold(std::optional<Konveyor::Anim::Duration> minimap, std::optional<Konveyor::Anim::Duration> peek)
{
    Konveyor::Layout::MetaHold result;
    result.setOptions({minimap, peek});
    return result;
}

}
