#include "plugin/statefile.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>

namespace Konveyor
{

StateFile::StateFile(const QString &name)
    : m_path(QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + QStringLiteral("/konveyor/") + name)
{ }

QJsonObject StateFile::load() const
{
    QFile file(m_path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError) {
        qWarning() << "konveyor: could not read" << m_path << error.errorString();
        return {};
    }
    return document.object();
}

void StateFile::save(const QJsonObject &json) const
{
    QDir().mkpath(QFileInfo(m_path).absolutePath());
    QSaveFile file(m_path);
    if (!file.open(QIODevice::WriteOnly)) {
        qWarning() << "konveyor: could not write" << m_path << file.errorString();
        return;
    }
    file.write(QJsonDocument(json).toJson(QJsonDocument::Compact));
    if (!file.commit()) {
        qWarning() << "konveyor: could not write" << m_path << file.errorString();
    }
}

void StateFile::remove() const
{
    QFile::remove(m_path);
}

}
