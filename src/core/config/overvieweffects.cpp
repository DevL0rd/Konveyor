#include "config/color.h"
#include "config/sections.h"

#include <algorithm>
#include <utility>

namespace Konveyor::Config
{

namespace
{

template<typename Look, typename Fill> void decodeToggledBlock(const Kdl::Node &node, Look &look, Fill fill)
{
    expectOnlyChildren(node);
    bool on = false;
    bool off = false;
    NodeTable table;
    addToggleHandlers(table, on, off);
    fill(table, look);
    decodeChildren(node, table);
    look.enabled = decodeToggle(node, on, off).value_or(true);
}

void decodeBackdrop(const Kdl::Node &node, OverviewBackdropLook &look)
{
    decodeToggledBlock(node, look, [](NodeTable &table, OverviewBackdropLook &target) {
        table.insert(QStringLiteral("blur"), [&target](const Kdl::Node &child) { target.blur = boundedNumberArgument(child, 0, 1); });
        table.insert(
            QStringLiteral("desaturate"), [&target](const Kdl::Node &child) { target.desaturate = boundedNumberArgument(child, 0, 1); });
        table.insert(QStringLiteral("tint"), [&target](const Kdl::Node &child) { target.tint = decodePaintNode(child); });
        table.insert(QStringLiteral("tint-strength"),
            [&target](const Kdl::Node &child) { target.tintStrength = boundedNumberArgument(child, 0, 1); });
        table.insert(
            QStringLiteral("parallax"), [&target](const Kdl::Node &child) { target.parallax = boundedNumberArgument(child, 0, 0.1); });
    });
}

void decodeVignette(const Kdl::Node &node, OverviewVignette &look)
{
    decodeToggledBlock(node, look, [](NodeTable &table, OverviewVignette &target) {
        table.insert(
            QStringLiteral("strength"), [&target](const Kdl::Node &child) { target.strength = boundedNumberArgument(child, 0, 1); });
        table.insert(QStringLiteral("radius"), [&target](const Kdl::Node &child) { target.radius = boundedNumberArgument(child, 0, 1.5); });
        table.insert(
            QStringLiteral("softness"), [&target](const Kdl::Node &child) { target.softness = boundedNumberArgument(child, 0.05, 1.5); });
        table.insert(QStringLiteral("shape"), [&target](const Kdl::Node &child) {
            static const VignetteShape shapes[] = {VignetteShape::Ellipse, VignetteShape::Edges};
            target.shape = shapes[keywordArgument(child, {QStringLiteral("ellipse"), QStringLiteral("edges")})];
        });
        table.insert(QStringLiteral("color"), [&target](const Kdl::Node &child) { target.color = decodePaintNode(child); });
        table.insert(QStringLiteral("over-windows"), [&target](const Kdl::Node &child) { target.overWindows = flagArgument(child); });
    });
}

void decodeShadows(const Kdl::Node &node, OverviewShadows &look)
{
    decodeToggledBlock(node, look, [](NodeTable &table, OverviewShadows &target) {
        table.insert(
            QStringLiteral("strength"), [&target](const Kdl::Node &child) { target.strength = boundedNumberArgument(child, 0, 1); });
        table.insert(QStringLiteral("radius"), [&target](const Kdl::Node &child) { target.radius = boundedNumberArgument(child, 0, 128); });
        table.insert(
            QStringLiteral("offset"), [&target](const Kdl::Node &child) { target.offset = boundedNumberArgument(child, -64, 64); });
    });
}

void decodeDepth(const Kdl::Node &node, OverviewDepth &look)
{
    decodeToggledBlock(node, look, [](NodeTable &table, OverviewDepth &target) {
        table.insert(QStringLiteral("fade"), [&target](const Kdl::Node &child) { target.fade = boundedNumberArgument(child, 0, 1); });
        table.insert(
            QStringLiteral("desaturate"), [&target](const Kdl::Node &child) { target.desaturate = boundedNumberArgument(child, 0, 1); });
        table.insert(QStringLiteral("reach"), [&target](const Kdl::Node &child) { target.reach = boundedNumberArgument(child, 0, 4); });
    });
}

void decodeHover(const Kdl::Node &node, OverviewHover &look)
{
    decodeToggledBlock(node, look, [](NodeTable &table, OverviewHover &target) {
        table.insert(QStringLiteral("lift"), [&target](const Kdl::Node &child) { target.lift = boundedNumberArgument(child, 0, 0.1); });
        table.insert(QStringLiteral("glow"), [&target](const Kdl::Node &child) { target.glow = boundedNumberArgument(child, 0, 1); });
        table.insert(
            QStringLiteral("glow-radius"), [&target](const Kdl::Node &child) { target.glowRadius = boundedNumberArgument(child, 0, 96); });
        table.insert(QStringLiteral("glow-color"), [&target](const Kdl::Node &child) { target.glowColor = decodePaintNode(child); });
        table.insert(QStringLiteral("pulse"), [&target](const Kdl::Node &child) { target.pulse = flagArgument(child); });
    });
}

void decodeEdgeGlow(const Kdl::Node &node, OverviewEdgeGlow &look)
{
    decodeToggledBlock(node, look, [](NodeTable &table, OverviewEdgeGlow &target) {
        table.insert(
            QStringLiteral("strength"), [&target](const Kdl::Node &child) { target.strength = boundedNumberArgument(child, 0, 1); });
        table.insert(QStringLiteral("size"), [&target](const Kdl::Node &child) { target.size = boundedNumberArgument(child, 8, 256); });
        table.insert(QStringLiteral("color"), [&target](const Kdl::Node &child) { target.color = decodePaintNode(child); });
    });
}

void decodeAmbient(const Kdl::Node &node, OverviewAmbient &look)
{
    decodeToggledBlock(node, look, [](NodeTable &table, OverviewAmbient &target) {
        table.insert(QStringLiteral("style"), [&target](const Kdl::Node &child) {
            static const AmbientStyle styles[] = {AmbientStyle::Stars, AmbientStyle::Motes};
            target.style = styles[keywordArgument(child, {QStringLiteral("stars"), QStringLiteral("motes")})];
        });
        table.insert(QStringLiteral("density"), [&target](const Kdl::Node &child) { target.density = boundedNumberArgument(child, 0, 1); });
        table.insert(QStringLiteral("speed"), [&target](const Kdl::Node &child) { target.speed = boundedNumberArgument(child, 0, 2); });
        table.insert(QStringLiteral("size"), [&target](const Kdl::Node &child) { target.size = boundedNumberArgument(child, 0.5, 6); });
        table.insert(QStringLiteral("twinkle"), [&target](const Kdl::Node &child) { target.twinkle = boundedNumberArgument(child, 0, 1); });
        table.insert(QStringLiteral("opacity"), [&target](const Kdl::Node &child) { target.opacity = boundedNumberArgument(child, 0, 1); });
        table.insert(QStringLiteral("color"), [&target](const Kdl::Node &child) { target.color = decodePaintNode(child); });
    });
}

void decodeCascade(const Kdl::Node &node, OverviewCascade &look)
{
    decodeToggledBlock(node, look, [](NodeTable &table, OverviewCascade &target) {
        table.insert(QStringLiteral("spread"), [&target](const Kdl::Node &child) { target.spread = boundedNumberArgument(child, 0, 0.6); });
        table.insert(QStringLiteral("origin"), [&target](const Kdl::Node &child) {
            static const CascadeOrigin origins[] = {CascadeOrigin::Pointer, CascadeOrigin::Selection};
            target.origin = origins[keywordArgument(child, {QStringLiteral("pointer"), QStringLiteral("selection")})];
        });
    });
}

void decodeSelection(LoadContext &context, const Kdl::Node &node, OverviewSelectionLook &look)
{
    expectOnlyChildren(node);
    NodeTable table;
    table.insert(QStringLiteral("glide"), [&look](const Kdl::Node &child) { look.glide = flagArgument(child); });
    table.insert(QStringLiteral("style"), [&look, &context](const Kdl::Node &child) {
        look.style = stringArgument(child);
        context.overviewStyleAt = child.location;
    });
    decodeChildren(node, table);
}

void decodeSeparators(const Kdl::Node &node, OverviewSeparatorLook &look)
{
    expectOnlyChildren(node);
    NodeTable table;
    table.insert(QStringLiteral("reveal"), [&look](const Kdl::Node &child) { look.reveal = flagArgument(child); });
    decodeChildren(node, table);
}

OverviewEffectsPreset decodePreset(const Kdl::Node &node)
{
    static const OverviewEffectsPreset presets[]
        = {OverviewEffectsPreset::None, OverviewEffectsPreset::Subtle, OverviewEffectsPreset::Default, OverviewEffectsPreset::Showy};
    return presets[keywordArgument(
        node, {QStringLiteral("none"), QStringLiteral("subtle"), QStringLiteral("default"), QStringLiteral("showy")})];
}

}

void decodeOverviewEffects(LoadContext &context, const Kdl::Node &node, OverviewEffects &effects)
{
    expectNoArguments(node);
    expectOnlyChildren(node);
    OverviewEffects result;
    for (const Kdl::Node &child : node.children) {
        if (child.name == QStringLiteral("preset")) {
            result = overviewEffectsPreset(decodePreset(child));
        }
    }
    NodeTable table;
    table.insert(QStringLiteral("preset"), [](const Kdl::Node &) { });
    table.insert(QStringLiteral("backdrop"), [&result](const Kdl::Node &child) { decodeBackdrop(child, result.backdrop); });
    table.insert(QStringLiteral("vignette"), [&result](const Kdl::Node &child) { decodeVignette(child, result.vignette); });
    table.insert(QStringLiteral("shadows"), [&result](const Kdl::Node &child) { decodeShadows(child, result.shadows); });
    table.insert(QStringLiteral("depth"), [&result](const Kdl::Node &child) { decodeDepth(child, result.depth); });
    table.insert(QStringLiteral("hover"), [&result](const Kdl::Node &child) { decodeHover(child, result.hover); });
    table.insert(
        QStringLiteral("selection"), [&result, &context](const Kdl::Node &child) { decodeSelection(context, child, result.selection); });
    table.insert(QStringLiteral("edge-glow"), [&result](const Kdl::Node &child) { decodeEdgeGlow(child, result.edgeGlow); });
    table.insert(QStringLiteral("separators"), [&result](const Kdl::Node &child) { decodeSeparators(child, result.separators); });
    table.insert(QStringLiteral("ambient"), [&result](const Kdl::Node &child) { decodeAmbient(child, result.ambient); });
    table.insert(QStringLiteral("cascade"), [&result](const Kdl::Node &child) { decodeCascade(child, result.cascade); });
    decodeChildren(node, table);
    effects = std::move(result);
}

void validateOverviewEffects(const LoadContext &context)
{
    const QString &style = context.config.overviewEffects.selection.style;
    if (style == kSelectionStyleRing || style == kSelectionStyleFocusRing) {
        return;
    }
    const bool defined
        = std::ranges::any_of(context.config.borderStyles, [&style](const BorderStyle &candidate) { return candidate.name == style; });
    if (!defined) {
        failAt(*context.overviewStyleAt,
            QStringLiteral("selection style %1 must be \"ring\", \"focus-ring\" or the name of a defined border-style")
                .arg(quoteName(style)));
    }
}

}
