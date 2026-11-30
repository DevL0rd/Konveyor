#pragma once

#include "config/decode.h"
#include "config/types.h"

#include <QHash>
#include <QString>
#include <QStringList>

#include <optional>

namespace Konveyor::Config
{

struct LoadContext
{
    Config config;
    QStringList files;
    QStringList warnings;
    QHash<QString, QString> texts;
    QString rootDir;
    QStringList workspaceNames;
    QHash<QString, std::pair<QString, Kdl::Location>> bindNodes;
    int recursion = 0;
    std::optional<Kdl::Location> minimapDelayAt;
    std::optional<Kdl::Location> peekDelayAt;
    std::optional<Kdl::Location> overviewStyleAt;
};

BorderRule decodeBorderRule(const Kdl::Node &node);
void decodeBorderStyle(LoadContext &context, const Kdl::Node &node);
LayerDrive decodeLayerDrive(const Kdl::Node &node);
QList<Signal> decodeFireOn(const Kdl::Node &node);
EventEffects decodeEventEffects(const Kdl::Node &node);
void mergeEventEffects(EventEffects &base, const EventEffects &part);
void warnAboutUnknownBorderStyles(LoadContext &context);
TabIndicatorPart decodeTabIndicatorPart(const Kdl::Node &node);
InsertHintPart decodeInsertHintPart(const Kdl::Node &node);
Struts decodeStruts(const Kdl::Node &node);
QList<PresetSize> decodePresetSizes(const Kdl::Node &node);
std::optional<PresetSize> decodeDefaultPresetSize(const Kdl::Node &node);
QList<PresetSize> defaultColumnWidthPresets();
QList<PresetSize> defaultWindowHeightPresets();
CornerRadius decodeCornerRadius(const Kdl::Node &node);
HotCorners decodeHotCorners(const Kdl::Node &node);

LayoutPart decodeLayoutPart(const Kdl::Node &node, bool enableEmptyBorder);
void mergeBorder(Border &base, const BorderRule &part);

Animations defaultAnimations();
void decodeAnimations(const Kdl::Node &node, Animations &animations);
void decodeGestures(const Kdl::Node &node, Gestures &gestures);
void decodeInput(const Kdl::Node &node, Input &input);
void decodePeekDesktop(LoadContext &context, const Kdl::Node &node, PeekDesktop &peek);
void decodeOverview(const Kdl::Node &node, Overview &overview);
void decodeMinimap(LoadContext &context, const Kdl::Node &node, Minimap &minimap);
void decodeZoom(const Kdl::Node &node, Zoom &zoom);
void decodeOverviewEffects(LoadContext &context, const Kdl::Node &node, OverviewEffects &effects);
void validateOverviewEffects(const LoadContext &context);
void validateOverview(const LoadContext &context);
void decodeOutput(LoadContext &context, const Kdl::Node &node);
void decodeMonitorProfile(LoadContext &context, const Kdl::Node &node);
void decodeWorkspace(LoadContext &context, const Kdl::Node &node);

int qtKeyFromKeysym(quint32 keysym);
Qt::KeyboardModifiers qtModifiers(BindModifiers modifiers);

WindowRule decodeWindowRule(const Kdl::Node &node);
void decodeBinds(LoadContext &context, const Kdl::Node &node);
void resolveBinds(LoadContext &context);

void processNode(LoadContext &context, const Kdl::Node &node, const QString &baseDir, const QStringList &stack);
void processDocument(LoadContext &context, const Kdl::Document &document, const QString &baseDir, const QStringList &stack);
void processInclude(LoadContext &context, const Kdl::Node &node, const QString &baseDir, const QStringList &stack);

}
