#include "overview/canvasrenderer.h"

#include "decorations/styledborders.h"
#include "render/borderlayer.h"

#include <effect/effecthandler.h>
#include <effect/effectwindow.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace Konveyor
{

namespace
{

QRectF scaledAbout(const QRectF &rect, QPointF centre, double factor)
{
    return QRectF(centre + factor * (rect.topLeft() - centre), rect.size() * factor);
}

double grownBy(const Config::Config &config, const Config::OverviewEffects &looks)
{
    const double glow = looks.hover.enabled ? looks.hover.glowRadius : 0.0;
    const double shadow = looks.shadows.enabled ? 1.6 * looks.shadows.radius + 2.0 * std::abs(looks.shadows.offset) : 0.0;
    return std::max({glow, shadow, config.layout.focusRing.width}) + 2.0;
}

}

void CanvasRenderer::liftPlacement(Placement &placement, const Pass &pass) const
{
    const double amount = m_looks.hover.enabled ? m_looks.hover.lift * pass.ramps.windows : 0.0;
    const QPointF centre = placement.rest.center();
    const QRectF rested = placement.painted;
    placement.lift = 1.0 + amount * m_motion.lift(placement.id);
    placement.screen = Layout::liftedRect(placement.rest, placement.lift - 1.0);
    placement.painted = scaledAbout(rested, centre, placement.lift);
    placement.zoom *= placement.lift;
    placement.baseScreen = placement.screen.topLeft();
    placement.anchor = placement.baseScreen - placement.zoom * QPointF(placement.base->frameGeometry().topLeft());
    placement.reach = rested.united(scaledAbout(rested, centre, 1.0 + amount));
}

void CanvasRenderer::fadeByDepth(KWin::WindowPaintData &data, const Placement &placement) const
{
    if (!m_looks.depth.enabled) {
        return;
    }
    const Pass &pass = *m_passes.constFind(placement.output);
    const double held = 1.0 - std::min(1.0, m_motion.lift(placement.id));
    const double recede = Layout::rowRecede(placement.row, pass.viewRow, m_looks.depth.reach) * pass.ramps.windows * held;
    if (recede <= 0.0) {
        return;
    }
    data.multiplyBrightness(1.0 - m_looks.depth.fade * recede);
    data.multiplySaturation(1.0 - m_looks.depth.desaturate * recede);
}

void CanvasRenderer::elevateSelection()
{
    QList<QPointer<KWin::EffectWindow>> wanted;
    if (m_selection && m_looks.hover.enabled && m_looks.hover.lift > 0.0) {
        QRectF covered;
        for (KWin::EffectWindow *window : KWin::effects->stackingOrder()) {
            const auto placement = m_placements.constFind(window);
            if (placement == m_placements.constEnd()) {
                continue;
            }
            if (placement->id == *m_selection) {
                covered = covered.united(placement->rest);
                wanted.append(window);
            } else if (!wanted.isEmpty() && placement->screen.intersects(covered)) {
                wanted.append(window);
            }
        }
    }
    if (wanted == m_elevated) {
        return;
    }
    releaseElevation();
    for (KWin::EffectWindow *window : std::as_const(wanted)) {
        KWin::effects->setElevatedWindow(window, true);
    }
    m_elevated = std::move(wanted);
}

void CanvasRenderer::releaseElevation()
{
    for (const QPointer<KWin::EffectWindow> &window : std::as_const(m_elevated)) {
        if (window) {
            KWin::effects->setElevatedWindow(window, false);
        }
    }
    m_elevated.clear();
}

void CanvasRenderer::holdStill(bool still)
{
    m_still = still;
    m_motion.setStill(still);
    if (m_engaged) {
        KWin::effects->addRepaintFull();
    }
}

void CanvasRenderer::postPaintScreen()
{
    m_motion.settle();
    if (m_engaged) {
        addMotionRepaints();
    }
}

void CanvasRenderer::addMotionRepaints() const
{
    const double margin = grownBy(host().config(), m_looks);
    for (const Placement &placement : m_placements) {
        if (placement.visible && m_motion.lifting(placement.id)) {
            KWin::effects->addRepaint(KWin::RectF(placement.reach.adjusted(-margin, -margin, margin, margin)));
        }
    }
    const bool pulsing = m_looks.hover.enabled && m_looks.hover.pulse && m_looks.hover.glow > 0.0 && !m_still;
    for (const Pass &pass : m_passes) {
        if (m_looks.ambient.enabled && !m_still && pass.ramps.ambient > 0.0) {
            KWin::effects->addRepaint(KWin::RectF(pass.stack.geometry));
        }
        addRingRepaint(pass, pulsing, margin);
    }
}

void CanvasRenderer::addRingRepaint(const Pass &pass, bool pulsing, double margin) const
{
    const std::optional<ShownRing> target = targetRing(pass);
    if (!target) {
        return;
    }
    QRectF moving = ringScreen(pass, *target);
    const std::optional<ShownRing> &from = m_motion.glideFrom();
    if (m_motion.glide() && from && from->output == target->output) {
        moving = moving.united(ringScreen(pass, *from));
    } else if (!pulsing || pass.ramps.windows <= 0.0) {
        return;
    }
    KWin::effects->addRepaint(KWin::RectF(moving.adjusted(-margin, -margin, margin, margin)));
}

QColor CanvasRenderer::colourOf(const Config::Paint &paint) const
{
    if (paint.gradient) {
        return paint.gradient->from;
    }
    return resolvedColors(m_accent, {paint}).constFirst();
}

double CanvasRenderer::seconds() const
{
    return m_still ? Render::kFrozenParticleSeconds : Anim::toSeconds(m_time - m_engagedAt);
}

}
