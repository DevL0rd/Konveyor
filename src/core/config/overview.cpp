#include "config/sections.h"

namespace Konveyor::Config
{

namespace
{

double boundedFraction(const Kdl::Node &node, double min, double max)
{
    const double value = numberArgument(node, AnyNumber);
    if (value < min || value > max) {
        fail(node, QStringLiteral("%1 must be between %2 and %3").arg(node.name).arg(min).arg(max));
    }
    return value;
}

void decodeOverviewKeys(const Kdl::Node &node, Overview &overview, bool &on, bool &off)
{
    NodeTable table;
    addToggleHandlers(table, on, off);
    table.insert(QStringLiteral("backdrop-dim"),
        [&overview](const Kdl::Node &child) { overview.backdropDim = numberArgument(child, Range {0, 1}); });
    table.insert(QStringLiteral("offscreen-indicators"),
        [&overview](const Kdl::Node &child) { overview.offscreenIndicators = flagArgument(child); });
    decodeChildren(node, table);
}

}

void decodeOverview(const Kdl::Node &node, Overview &overview)
{
    expectOnlyChildren(node);
    bool on = false;
    bool off = false;
    decodeOverviewKeys(node, overview, on, off);
    overview.enabled = decodeToggle(node, on, off).value_or(true);
}

void decodeMinimap(LoadContext &context, const Kdl::Node &node, Minimap &minimap)
{
    expectOnlyChildren(node);
    bool on = false;
    bool off = false;
    NodeTable table;
    addToggleHandlers(table, on, off);
    table.insert(QStringLiteral("delay-ms"), [&minimap, &context](const Kdl::Node &child) {
        minimap.delayMs = static_cast<int>(integerArgument(child, Range {0, 65535}));
        context.minimapDelayAt = child.location;
    });
    table.insert(QStringLiteral("size"), [&minimap](const Kdl::Node &child) { minimap.size = boundedFraction(child, 0.05, 0.5); });
    table.insert(QStringLiteral("max-width"), [&minimap](const Kdl::Node &child) { minimap.maxWidth = boundedFraction(child, 0.1, 1.0); });
    table.insert(QStringLiteral("workspaces"), [&minimap](const Kdl::Node &child) {
        static const MinimapWorkspaces choices[] = {MinimapWorkspaces::Current, MinimapWorkspaces::Adjacent, MinimapWorkspaces::All};
        minimap.workspaces
            = choices[keywordArgument(child, {QStringLiteral("current"), QStringLiteral("adjacent"), QStringLiteral("all")})];
    });
    table.insert(QStringLiteral("windows"), [&minimap](const Kdl::Node &child) {
        minimap.windows = keywordArgument(child, {QStringLiteral("live"), QStringLiteral("outlines")}) == 0 ? MinimapWindows::Live
                                                                                                            : MinimapWindows::Outlines;
    });
    table.insert(QStringLiteral("shortcut-hint"), [&minimap](const Kdl::Node &child) { minimap.shortcutHint = flagArgument(child); });
    decodeChildren(node, table);
    minimap.enabled = decodeToggle(node, on, off).value_or(true);
}

void decodeZoom(const Kdl::Node &node, Zoom &zoom)
{
    expectOnlyChildren(node);
    NodeTable table;
    table.insert(QStringLiteral("magnifier"), [&zoom](const Kdl::Node &child) { zoom.magnifier = flagArgument(child); });
    table.insert(
        QStringLiteral("touchpad-speed"), [&zoom](const Kdl::Node &child) { zoom.touchpadSpeed = boundedFraction(child, 0.0005, 0.05); });
    decodeChildren(node, table);
}

void validateOverview(const LoadContext &context)
{
    const Config &config = context.config;
    if (!config.minimap.enabled || !config.experiments.peekDesktop.enabled
        || config.minimap.delayMs <= config.experiments.peekDesktop.delayMs) {
        return;
    }
    const Kdl::Location location = context.minimapDelayAt ? *context.minimapDelayAt : *context.peekDelayAt;
    failAt(location,
        QStringLiteral("minimap delay-ms (%1) must not exceed experiments peek-desktop delay-ms (%2)")
            .arg(config.minimap.delayMs)
            .arg(config.experiments.peekDesktop.delayMs));
}

}
