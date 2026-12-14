#include "overview/magnifierbridge.h"

#include "config/log.h"

#include <effect/effect.h>
#include <effect/effecthandler.h>

#include <QMetaMethod>
#include <QMetaObject>

#include <algorithm>
#include <cmath>

namespace Konveyor
{

namespace
{

constexpr double StepMillisecondsPerFactor = 150.0;
constexpr double MaximumMagnification = 100.0;

}

bool hasMethodNamed(const QMetaObject *meta, const QByteArray &name)
{
    for (int index = 0; index < meta->methodCount(); ++index) {
        if (meta->method(index).name() == name) {
            return true;
        }
    }
    return false;
}

bool MagnifierBridge::refresh()
{
    m_zoom = KWin::effects->findEffect(QStringLiteral("zoom"));
    if (!m_zoom) {
        m_usable = false;
        return false;
    }
    const QMetaObject *meta = m_zoom->metaObject();
    m_usable = hasMethodNamed(meta, "zoomTo") && meta->indexOfProperty("targetZoom") >= 0 && meta->indexOfProperty("zoomFactor") >= 0;
    return m_usable;
}

void MagnifierBridge::fail(const QString &reason)
{
    if (m_usable) {
        qCCritical(lcKonveyor) << "konveyor: the magnifier band is off:" << reason;
    }
    m_usable = false;
}

std::optional<double> MagnifierBridge::number(const char *property)
{
    bool ok = false;
    const double value = m_zoom->property(property).toDouble(&ok);
    if (!ok || !std::isfinite(value)) {
        fail(QStringLiteral("KDE Zoom's %1 is not a number").arg(QLatin1StringView(property)));
        return std::nullopt;
    }
    return value;
}

bool MagnifierBridge::isActive() const
{
    return KWin::effects->isEffectActive(QStringLiteral("zoom"));
}

std::optional<Layout::KdeState> MagnifierBridge::read(Anim::Duration framePeriod)
{
    if (!m_usable) {
        return std::nullopt;
    }
    if (!m_zoom) {
        fail(QStringLiteral("KDE Zoom was unloaded"));
        return std::nullopt;
    }
    const std::optional<double> step = number("zoomFactor");
    const std::optional<double> target = number("targetZoom");
    if (!step || !target) {
        return std::nullopt;
    }
    if (!(*step > 1.0)) {
        fail(QStringLiteral("KDE Zoom's zoom factor %1 does not exceed 1").arg(*step));
        return std::nullopt;
    }
    const Anim::Duration stepTime = Anim::durationFromSeconds(StepMillisecondsPerFactor * *step / 1000.0) + framePeriod;
    return Layout::KdeState {*target, isActive(), *step, stepTime};
}

bool MagnifierBridge::zoomTo(double factor)
{
    if (!m_usable) {
        return false;
    }
    if (!m_zoom) {
        fail(QStringLiteral("KDE Zoom was unloaded"));
        return false;
    }
    if (!QMetaObject::invokeMethod(m_zoom.data(), "zoomTo", Q_ARG(double, std::clamp(factor, 1.0, MaximumMagnification)))) {
        fail(QStringLiteral("KDE Zoom refused its zoomTo call"));
        return false;
    }
    return true;
}

}
