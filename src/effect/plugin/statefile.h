#pragma once

#include <QJsonObject>
#include <QString>

namespace Konveyor
{

class StateFile
{
public:
    explicit StateFile(const QString &name);

    QJsonObject load() const;
    void save(const QJsonObject &json) const;
    void remove() const;

private:
    QString m_path;
};

}
