#pragma once

#include "anim/duration.h"
#include "layout/overview/zoomtypes.h"

#include <QByteArray>
#include <QPointer>

#include <optional>

class QMetaObject;

namespace KWin
{
class Effect;
}

namespace Konveyor
{

bool hasMethodNamed(const QMetaObject *meta, const QByteArray &name);

class MagnifierBridge
{
public:
    bool refresh();
    bool isUsable() const { return m_usable && m_zoom; }

    std::optional<Layout::KdeState> read(Anim::Duration framePeriod);
    bool isActive() const;
    bool zoomTo(double factor);

private:
    std::optional<double> number(const char *property);
    void fail(const QString &reason);

    QPointer<KWin::Effect> m_zoom;
    bool m_usable = false;
};

}
