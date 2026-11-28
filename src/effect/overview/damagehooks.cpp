#include "overview/damagehooks.h"

#include <core/output.h>
#include <effect/effecthandler.h>
#include <effect/effectwindow.h>

#include <QSet>

#include <algorithm>
#include <iterator>
#include <limits>

namespace Konveyor
{

namespace
{

double distanceTo(const QRectF &area, QPointF point)
{
    const double dx = std::max({area.left() - point.x(), 0.0, point.x() - area.right()});
    const double dy = std::max({area.top() - point.y(), 0.0, point.y() - area.bottom()});
    return dx * dx + dy * dy;
}

QRectF homePixel(const KWin::EffectWindow *window)
{
    const QPointF centre = QRectF(window->frameGeometry()).center();
    QRectF nearest;
    double best = std::numeric_limits<double>::max();
    for (const KWin::LogicalOutput *output : KWin::effects->screens()) {
        const QRectF area = output->geometryF();
        const double distance = distanceTo(area, centre);
        if (distance < best) {
            best = distance;
            nearest = area;
        }
    }
    const double x = std::clamp(centre.x(), nearest.left(), std::max(nearest.left(), nearest.right() - 1.0));
    const double y = std::clamp(centre.y(), nearest.top(), std::max(nearest.top(), nearest.bottom() - 1.0));
    return QRectF(x, y, 1.0, 1.0);
}

}

DamageHooks::DamageHooks()
{
    connect(KWin::effects, &KWin::EffectsHandler::windowClosed, this, &DamageHooks::forget);
    connect(KWin::effects, &KWin::EffectsHandler::windowDeleted, this, &DamageHooks::forget);
}

DamageHooks::~DamageHooks()
{
    releaseAll();
}

void DamageHooks::set(HoldOwner owner, const QHash<KWin::EffectWindow *, QRectF> &painted)
{
    if (painted.isEmpty()) {
        m_painted.erase(owner);
    } else {
        m_painted[owner] = painted;
    }
    reconnect();
}

void DamageHooks::release(HoldOwner owner)
{
    m_painted.erase(owner);
    reconnect();
}

void DamageHooks::releaseAll()
{
    m_painted.clear();
    reconnect();
}

bool DamageHooks::isEmpty() const
{
    return m_connections.isEmpty();
}

void DamageHooks::damaged(KWin::EffectWindow *window)
{
    for (const auto &[owner, painted] : m_painted) {
        const auto found = painted.constFind(window);
        if (found != painted.constEnd()) {
            KWin::effects->addRepaint(KWin::RectF(*found));
        }
    }
    KWin::effects->addRepaint(KWin::RectF(homePixel(window)));
}

void DamageHooks::forget(KWin::EffectWindow *window)
{
    for (auto it = m_painted.begin(); it != m_painted.end();) {
        it->second.remove(window);
        it = it->second.isEmpty() ? m_painted.erase(it) : std::next(it);
    }
    reconnect();
}

void DamageHooks::reconnect()
{
    QSet<KWin::EffectWindow *> wanted;
    for (const auto &[owner, painted] : m_painted) {
        for (auto it = painted.constBegin(); it != painted.constEnd(); ++it) {
            wanted.insert(it.key());
        }
    }
    for (auto it = m_connections.begin(); it != m_connections.end();) {
        if (wanted.contains(it.key())) {
            ++it;
            continue;
        }
        disconnect(*it);
        it = m_connections.erase(it);
    }
    for (KWin::EffectWindow *window : std::as_const(wanted)) {
        if (!m_connections.contains(window)) {
            m_connections.insert(window, connect(window, &KWin::EffectWindow::windowDamaged, this, &DamageHooks::damaged));
        }
    }
}

}
