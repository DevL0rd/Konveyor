#include "document/overviewdefaults.h"

#include "document/configdocument.h"
#include "document/nodecodec.h"

#include <QStringList>
#include <QVariantList>

namespace Konveyor::Settings
{

namespace
{

constexpr double oldBackdropDim = 0.4;

const QStringList &removedKeys()
{
    static const QStringList keys {
        QStringLiteral("overview/zoom"), QStringLiteral("overview/card-gap"), QStringLiteral("overview/card-radius")};
    return keys;
}

bool holdsOldDim(const Kdl::Node *dim)
{
    return dim && dim->arguments.size() == 1 && dim->arguments.first().isNumber() && dim->arguments.first().toDouble() == oldBackdropDim;
}

}

std::expected<QString, QString> migrateOverviewCanvas(const QString &text, const QString &, const QString &defaults)
{
    ConfigDocument document(text);
    for (const QString &path : removedKeys()) {
        while (document.find(path)) {
            if (const auto removed = document.remove(path); !removed) {
                return std::unexpected(removed.error());
            }
        }
    }
    const QString dimPath = QStringLiteral("overview/backdrop-dim");
    const ConfigDocument shippedDocument(defaults);
    const Kdl::Node *shipped = shippedDocument.find(dimPath);
    if (holdsOldDim(document.find(dimPath)) && shipped) {
        if (const auto set = document.setNode(dimPath, nodeToVariant(*shipped)); !set) {
            return std::unexpected(set.error());
        }
    }
    return document.text();
}

}
