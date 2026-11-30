#include "config/types/overvieweffects.h"

#include <QtGlobal>

namespace Konveyor::Config
{

namespace
{

OverviewEffects offEffects()
{
    OverviewEffects effects;
    effects.preset = OverviewEffectsPreset::None;
    effects.backdrop.enabled = false;
    effects.vignette.enabled = false;
    effects.shadows.enabled = false;
    effects.depth.enabled = false;
    effects.hover.enabled = false;
    effects.selection.glide = false;
    effects.edgeGlow.enabled = false;
    effects.separators.reveal = false;
    effects.ambient.enabled = false;
    effects.cascade.enabled = false;
    return effects;
}

OverviewEffects subtleEffects()
{
    OverviewEffects effects;
    effects.preset = OverviewEffectsPreset::Subtle;
    effects.backdrop.blur = 0.2;
    effects.backdrop.desaturate = 0.1;
    effects.backdrop.parallax = 0;
    effects.vignette.strength = 0.2;
    effects.vignette.radius = 0.6;
    effects.vignette.softness = 0.8;
    effects.shadows.strength = 0.3;
    effects.shadows.radius = 24;
    effects.shadows.offset = 8;
    effects.depth.enabled = false;
    effects.hover.lift = 0.02;
    effects.hover.glow = 0;
    effects.edgeGlow.enabled = false;
    return effects;
}

OverviewEffects showyEffects()
{
    OverviewEffects effects;
    effects.preset = OverviewEffectsPreset::Showy;
    effects.backdrop.blur = 0.6;
    effects.backdrop.desaturate = 0.25;
    effects.backdrop.tint = Paint {ColorSource::SystemAccent, QColor(), std::nullopt};
    effects.backdrop.tintStrength = 0.12;
    effects.backdrop.parallax = 0.06;
    effects.vignette.strength = 0.5;
    effects.vignette.radius = 0.45;
    effects.vignette.softness = 0.8;
    effects.vignette.overWindows = true;
    effects.shadows.strength = 0.55;
    effects.shadows.radius = 40;
    effects.shadows.offset = 14;
    effects.depth.fade = 0.35;
    effects.depth.desaturate = 0.5;
    effects.hover.lift = 0.05;
    effects.hover.glow = 0.7;
    effects.hover.glowRadius = 36;
    effects.hover.pulse = true;
    effects.edgeGlow.strength = 0.5;
    effects.edgeGlow.size = 96;
    effects.ambient.enabled = true;
    return effects;
}

}

OverviewEffects overviewEffectsPreset(OverviewEffectsPreset preset)
{
    switch (preset) {
    case OverviewEffectsPreset::None:
        return offEffects();
    case OverviewEffectsPreset::Subtle:
        return subtleEffects();
    case OverviewEffectsPreset::Default:
        return OverviewEffects {};
    case OverviewEffectsPreset::Showy:
        return showyEffects();
    }
    Q_UNREACHABLE();
}

}
