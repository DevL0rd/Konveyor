#include "values/configvalues.h"

namespace Konveyor::Settings
{

namespace
{

QString presetName(Config::OverviewEffectsPreset preset)
{
    switch (preset) {
    case Config::OverviewEffectsPreset::None:
        return QStringLiteral("none");
    case Config::OverviewEffectsPreset::Subtle:
        return QStringLiteral("subtle");
    case Config::OverviewEffectsPreset::Default:
        return QStringLiteral("default");
    case Config::OverviewEffectsPreset::Showy:
        return QStringLiteral("showy");
    }
    Q_UNREACHABLE();
}

QVariantMap lookValue(const Config::OverviewEffects &effects)
{
    const auto &backdrop = effects.backdrop;
    const auto &vignette = effects.vignette;
    const auto &shadows = effects.shadows;
    const auto &depth = effects.depth;
    const auto &hover = effects.hover;
    const auto &edgeGlow = effects.edgeGlow;
    const auto &ambient = effects.ambient;
    const auto &cascade = effects.cascade;
    return {
        {QStringLiteral("preset"), presetName(effects.preset)},
        {QStringLiteral("backdrop"),
            QVariantMap {{QStringLiteral("enabled"), backdrop.enabled}, {QStringLiteral("blur"), backdrop.blur},
                {QStringLiteral("desaturate"), backdrop.desaturate}, {QStringLiteral("tint"), paintValue(backdrop.tint)},
                {QStringLiteral("tint-strength"), backdrop.tintStrength}, {QStringLiteral("parallax"), backdrop.parallax}}},
        {QStringLiteral("vignette"),
            QVariantMap {{QStringLiteral("enabled"), vignette.enabled}, {QStringLiteral("strength"), vignette.strength},
                {QStringLiteral("radius"), vignette.radius}, {QStringLiteral("softness"), vignette.softness},
                {QStringLiteral("shape"),
                    vignette.shape == Config::VignetteShape::Ellipse ? QStringLiteral("ellipse") : QStringLiteral("edges")},
                {QStringLiteral("color"), paintValue(vignette.color)}, {QStringLiteral("over-windows"), vignette.overWindows}}},
        {QStringLiteral("shadows"),
            QVariantMap {{QStringLiteral("enabled"), shadows.enabled}, {QStringLiteral("strength"), shadows.strength},
                {QStringLiteral("radius"), shadows.radius}, {QStringLiteral("offset"), shadows.offset}}},
        {QStringLiteral("depth"),
            QVariantMap {{QStringLiteral("enabled"), depth.enabled}, {QStringLiteral("fade"), depth.fade},
                {QStringLiteral("desaturate"), depth.desaturate}, {QStringLiteral("reach"), depth.reach}}},
        {QStringLiteral("hover"),
            QVariantMap {{QStringLiteral("enabled"), hover.enabled}, {QStringLiteral("lift"), hover.lift},
                {QStringLiteral("glow"), hover.glow}, {QStringLiteral("glow-radius"), hover.glowRadius},
                {QStringLiteral("glow-color"), paintValue(hover.glowColor)}, {QStringLiteral("pulse"), hover.pulse}}},
        {QStringLiteral("selection"),
            QVariantMap {{QStringLiteral("glide"), effects.selection.glide}, {QStringLiteral("style"), effects.selection.style}}},
        {QStringLiteral("edge-glow"),
            QVariantMap {{QStringLiteral("enabled"), edgeGlow.enabled}, {QStringLiteral("strength"), edgeGlow.strength},
                {QStringLiteral("size"), edgeGlow.size}, {QStringLiteral("color"), paintValue(edgeGlow.color)}}},
        {QStringLiteral("separators"), QVariantMap {{QStringLiteral("reveal"), effects.separators.reveal}}},
        {QStringLiteral("ambient"),
            QVariantMap {{QStringLiteral("enabled"), ambient.enabled},
                {QStringLiteral("style"), ambient.style == Config::AmbientStyle::Stars ? QStringLiteral("stars") : QStringLiteral("motes")},
                {QStringLiteral("density"), ambient.density}, {QStringLiteral("speed"), ambient.speed},
                {QStringLiteral("size"), ambient.size}, {QStringLiteral("twinkle"), ambient.twinkle},
                {QStringLiteral("opacity"), ambient.opacity}, {QStringLiteral("color"), paintValue(ambient.color)}}},
        {QStringLiteral("cascade"),
            QVariantMap {{QStringLiteral("enabled"), cascade.enabled}, {QStringLiteral("spread"), cascade.spread},
                {QStringLiteral("origin"),
                    cascade.origin == Config::CascadeOrigin::Pointer ? QStringLiteral("pointer") : QStringLiteral("selection")}}},
    };
}

}

QVariantMap overviewEffectsValues(const Config::OverviewEffects &effects)
{
    QVariantMap presets;
    for (const auto preset : {Config::OverviewEffectsPreset::None, Config::OverviewEffectsPreset::Subtle,
             Config::OverviewEffectsPreset::Default, Config::OverviewEffectsPreset::Showy}) {
        presets.insert(presetName(preset), lookValue(Config::overviewEffectsPreset(preset)));
    }
    QVariantMap value = lookValue(effects);
    value.insert(QStringLiteral("presets"), presets);
    return value;
}

}
