#include "plugin/konveyoreffect_p.h"

#include "document/configoperations.h"

#include <QJsonDocument>
#include <QJsonObject>

namespace Konveyor
{

QString KonveyorEffect::setConfigJson(const QString &json)
{
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(json.toUtf8(), &error);
    if (error.error != QJsonParseError::NoError || !document.isObject()) {
        return QStringLiteral("Invalid settings JSON: ") + error.errorString();
    }
    const QJsonObject batch = document.object();
    if (const auto valid = Settings::validateTaskbarOperations(batch); !valid) {
        return valid.error();
    }
    if (!batch.value(QStringLiteral("config")).toArray().isEmpty()) {
        const auto rewritten = d->config.rewrite([&](const QString &text) { return Settings::applyConfigOperations(text, batch); });
        if (!rewritten) {
            return rewritten.error();
        }
    }
    if (const auto written = Settings::applyTaskbarOperations(batch); !written) {
        return QStringLiteral("The config was written but the taskbar settings were not: ") + written.error();
    }
    return {};
}

}
