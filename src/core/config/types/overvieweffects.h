#pragma once

#include "config/types/paint.h"

#include <QString>

namespace Konveyor::Config
{

enum class OverviewEffectsPreset
{
    None,
    Subtle,
    Default,
    Showy
};

enum class VignetteShape
{
    Ellipse,
    Edges
};

enum class AmbientStyle
{
    Stars,
    Motes
};

enum class CascadeOrigin
{
    Pointer,
    Selection
};

inline constexpr QLatin1StringView kSelectionStyleRing {"ring"};
inline constexpr QLatin1StringView kSelectionStyleFocusRing {"focus-ring"};

struct OverviewBackdropLook
{
    bool enabled = true;
    double blur = 0.35;
    double desaturate = 0.15;
    Paint tint {ColorSource::Explicit, QColor(0, 0, 0), std::nullopt};
    double tintStrength = 0;
    double parallax = 0.03;
    bool operator==(const OverviewBackdropLook &) const = default;
};

struct OverviewVignette
{
    bool enabled = true;
    double strength = 0.3;
    double radius = 0.55;
    double softness = 0.75;
    VignetteShape shape = VignetteShape::Ellipse;
    Paint color {ColorSource::Explicit, QColor(0, 0, 0), std::nullopt};
    bool overWindows = false;
    bool operator==(const OverviewVignette &) const = default;
};

struct OverviewShadows
{
    bool enabled = true;
    double strength = 0.4;
    double radius = 28;
    double offset = 10;
    bool operator==(const OverviewShadows &) const = default;
};

struct OverviewDepth
{
    bool enabled = true;
    double fade = 0.2;
    double desaturate = 0.25;
    double reach = 0.5;
    bool operator==(const OverviewDepth &) const = default;
};

struct OverviewHover
{
    bool enabled = true;
    double lift = 0.03;
    double glow = 0.35;
    double glowRadius = 22;
    Paint glowColor {ColorSource::SystemAccent, QColor(), std::nullopt};
    bool pulse = false;
    bool operator==(const OverviewHover &) const = default;
};

struct OverviewSelectionLook
{
    bool glide = true;
    QString style = QString(kSelectionStyleRing);
    bool operator==(const OverviewSelectionLook &) const = default;
};

struct OverviewEdgeGlow
{
    bool enabled = true;
    double strength = 0.3;
    double size = 56;
    Paint color {ColorSource::SystemAccent, QColor(), std::nullopt};
    bool operator==(const OverviewEdgeGlow &) const = default;
};

struct OverviewSeparatorLook
{
    bool reveal = true;
    bool operator==(const OverviewSeparatorLook &) const = default;
};

struct OverviewAmbient
{
    bool enabled = false;
    AmbientStyle style = AmbientStyle::Stars;
    double density = 0.4;
    double speed = 0.3;
    double size = 1.5;
    double twinkle = 0.5;
    double opacity = 0.6;
    Paint color {ColorSource::Explicit, QColor(255, 255, 255), std::nullopt};
    bool operator==(const OverviewAmbient &) const = default;
};

struct OverviewCascade
{
    bool enabled = false;
    double spread = 0.25;
    CascadeOrigin origin = CascadeOrigin::Pointer;
    bool operator==(const OverviewCascade &) const = default;
};

struct OverviewEffects
{
    OverviewEffectsPreset preset = OverviewEffectsPreset::Default;
    OverviewBackdropLook backdrop;
    OverviewVignette vignette;
    OverviewShadows shadows;
    OverviewDepth depth;
    OverviewHover hover;
    OverviewSelectionLook selection;
    OverviewEdgeGlow edgeGlow;
    OverviewSeparatorLook separators;
    OverviewAmbient ambient;
    OverviewCascade cascade;
    bool operator==(const OverviewEffects &) const = default;
};

OverviewEffects overviewEffectsPreset(OverviewEffectsPreset preset);

}
