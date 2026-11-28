#pragma once

#include "anim/duration.h"
#include "layout/overview/zoomtypes.h"

#include <QPointer>

#include <optional>

namespace KWin
{
class Effect;
}

namespace Konveyor
{

class MagnifierBridge
{
public:
    bool refresh();
    bool isUsable() const { return m_usable; }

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
