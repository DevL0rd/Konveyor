#include "config/color.h"
#include "config/loader.h"
#include "config/sections.h"

namespace Konveyor::Config
{

QList<PresetSize> defaultColumnWidthPresets()
{
    return {Proportion {0.25}, Proportion {0.5}, Proportion {0.75}, Proportion {1.0}};
}

QList<PresetSize> defaultWindowHeightPresets()
{
    return {Proportion {0.25}, Proportion {1.0 / 3.0}, Proportion {0.5}, Proportion {2.0 / 3.0}};
}

namespace
{

void mergeTabIndicator(TabIndicator &base, const TabIndicatorPart &part)
{
    if (part.enabled) {
        base.enabled = *part.enabled;
    }
    if (part.hideWhenSingleTab) {
        base.hideWhenSingleTab = *part.hideWhenSingleTab;
    }
    if (part.placeWithinColumn) {
        base.placeWithinColumn = *part.placeWithinColumn;
    }
    if (part.gap) {
        base.gap = *part.gap;
    }
    if (part.width) {
        base.width = *part.width;
    }
    if (part.lengthTotalProportion) {
        base.lengthTotalProportion = *part.lengthTotalProportion;
    }
    if (part.position) {
        base.position = *part.position;
    }
    if (part.gapsBetweenTabs) {
        base.gapsBetweenTabs = *part.gapsBetweenTabs;
    }
    if (part.cornerRadius) {
        base.cornerRadius = *part.cornerRadius;
    }
    mergeOptionalPaint(base.active, part.colors.active);
    mergePaint(base.inactive, part.colors.inactive);
    mergeOptionalPaint(base.urgent, part.colors.urgent);
}

void mergeInsertHint(InsertHint &base, const InsertHintPart &part)
{
    if (part.enabled) {
        base.enabled = *part.enabled;
    }
    mergePaint(base.paint, part.paint);
}

void mergeLayoutPlacement(Layout &base, const LayoutPart &part)
{
    if (part.groupAppWindows) {
        base.groupAppWindows = *part.groupAppWindows;
    }
    if (part.maxRowsPerColumn) {
        base.maxRowsPerColumn = *part.maxRowsPerColumn;
    }
    if (part.newWindowPlacement) {
        base.newWindowPlacement = *part.newWindowPlacement;
    }
}

void mergeLayoutWorkspaces(Layout &base, const LayoutPart &part)
{
    if (part.fixedWorkspaceCount) {
        base.fixedWorkspaceCount = *part.fixedWorkspaceCount;
    }
    if (part.horizontalDesktops) {
        base.horizontalDesktops = *part.horizontalDesktops;
    }
    if (part.wrapWorkspaces) {
        base.wrapWorkspaces = *part.wrapWorkspaces;
    }
    if (part.emptyWorkspaceAboveFirst) {
        base.emptyWorkspaceAboveFirst = *part.emptyWorkspaceAboveFirst;
    }
}

void mergeLayoutSizing(Layout &base, const LayoutPart &part)
{
    mergeLayoutPlacement(base, part);
    mergeLayoutWorkspaces(base, part);
    if (part.gaps) {
        base.gaps = *part.gaps;
    }
    if (part.centerFocusedColumn) {
        base.centerFocusedColumn = *part.centerFocusedColumn;
    }
    if (part.newColumnPosition) {
        base.newColumnPosition = *part.newColumnPosition;
    }
    if (part.alwaysCenterSingleColumn) {
        base.alwaysCenterSingleColumn = *part.alwaysCenterSingleColumn;
    }
    if (part.wrapColumns) {
        base.wrapColumns = *part.wrapColumns;
    }
    if (part.alwaysExpandSingleColumn) {
        base.alwaysExpandSingleColumn = *part.alwaysExpandSingleColumn;
    }
    if (part.rememberWindowSizes) {
        base.rememberWindowSizes = *part.rememberWindowSizes;
    }
    if (part.rememberWindowPositions) {
        base.rememberWindowPositions = *part.rememberWindowPositions;
    }
    if (part.restoreWindowsAtLogin) {
        base.restoreWindowsAtLogin = *part.restoreWindowsAtLogin;
    }
    if (part.floatChildWindows) {
        base.floatChildWindows = *part.floatChildWindows;
    }
    if (part.defaultColumnDisplay) {
        base.defaultColumnDisplay = *part.defaultColumnDisplay;
    }
    if (part.presetColumnWidths) {
        base.presetColumnWidths = *part.presetColumnWidths;
    }
    if (part.presetWindowHeights) {
        base.presetWindowHeights = *part.presetWindowHeights;
    }
    if (part.defaultColumnWidth) {
        base.defaultColumnWidth = *part.defaultColumnWidth;
    }
    if (part.struts) {
        base.struts = *part.struts;
    }
}

}

Layout mergedLayout(Layout base, const LayoutPart &part)
{
    mergeLayoutSizing(base, part);
    if (part.backgroundColor) {
        base.backgroundColor = *part.backgroundColor;
    }
    if (part.focusRingTransition) {
        base.focusRingTransition = *part.focusRingTransition;
    }
    if (part.focusRing) {
        mergeBorder(base.focusRing, *part.focusRing);
    }
    if (part.border) {
        mergeBorder(base.border, *part.border);
    }
    if (part.eventEffects) {
        mergeEventEffects(base.eventEffects, *part.eventEffects);
    }
    if (part.tabIndicator) {
        mergeTabIndicator(base.tabIndicator, *part.tabIndicator);
    }
    if (part.insertHint) {
        mergeInsertHint(base.insertHint, *part.insertHint);
    }
    if (base.presetColumnWidths.isEmpty()) {
        base.presetColumnWidths = defaultColumnWidthPresets();
    }
    if (base.presetWindowHeights.isEmpty()) {
        base.presetWindowHeights = defaultWindowHeightPresets();
    }
    return base;
}

void mergeBorder(Border &base, const BorderRule &part)
{
    if (part.enabled) {
        base.enabled = *part.enabled;
    }
    if (part.width) {
        base.width = *part.width;
    }
    mergePaint(base.active, part.active);
    mergePaint(base.inactive, part.inactive);
    mergePaint(base.urgent, part.urgent);
    mergeStyleNames(base, part);
}

}
