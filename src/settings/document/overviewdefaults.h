#pragma once

#include <QString>

#include <expected>

namespace Konveyor::Settings
{

std::expected<QString, QString> migrateOverviewCanvas(const QString &text, const QString &fileName, const QString &defaults);

}
