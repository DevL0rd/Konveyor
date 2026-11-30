#pragma once

#include "config/types.h"

#include <QString>
#include <QVariantMap>

namespace Konveyor::Settings
{

QVariantMap globalValues(const Config::Config &config);
QVariantMap layoutValues(const Config::Layout &layout);
QVariantMap overviewEffectsValues(const Config::OverviewEffects &effects);
QVariant colorValue(const QColor &color);
QVariant paintValue(const std::optional<Config::Paint> &paint);
QVariant sizeValue(const std::optional<Config::PresetSize> &size);
QVariantList borderStyleValues(const QList<Config::BorderStyle> &styles);
QVariantList parsedBorderStyleLayers(const QVariantMap &styleNode);
Config::BorderLayer borderLayerWithoutColors(const QVariantMap &value);

}
