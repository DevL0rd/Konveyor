#include "overview/canvasrenderer.h"

#include "config/log.h"

#include <core/renderviewport.h>
#include <effect/effecthandler.h>
#include <effect/effectwindow.h>

#include <algorithm>

namespace Konveyor
{

namespace
{

QRectF shifted(const QRectF &output, const Layout::WallpaperShift &shift)
{
    const QPointF centre = output.center();
    return QRectF(centre + shift.scale * (output.topLeft() - centre) + shift.offset, output.size() * shift.scale);
}

OverlayTarget clippedTo(const OverlayTarget &target, const QRectF &output)
{
    return {target.renderTarget, target.viewport, target.deviceRegion & target.viewport.mapToDeviceCoordinatesAligned(KWin::RectF(output))};
}

Config::CornerRadius scaled(const Config::CornerRadius &radius, double zoom)
{
    return {radius.topLeft * zoom, radius.topRight * zoom, radius.bottomRight * zoom, radius.bottomLeft * zoom};
}

}

bool CanvasRenderer::placeBackdrop(WindowPaint &paint, const Pass &pass)
{
    KWin::WindowPaintData &data = paint.data;
    data.multiplyBrightness(1.0 - m_dim * pass.frame.t);
    if (!m_looks.backdrop.enabled) {
        return true;
    }
    data.multiplySaturation(1.0 - m_looks.backdrop.desaturate * pass.ramps.backdrop);
    const Layout::WallpaperShift &shift = pass.shift;
    if (shift.scale == 1.0 && shift.offset.isNull()) {
        return true;
    }
    const QRectF output = pass.stack.geometry;
    paint.deviceRegion &= paint.viewport.mapToDeviceCoordinatesAligned(KWin::RectF(output));
    if (paint.deviceRegion.isEmpty()) {
        return false;
    }
    const QPointF position = paint.window->pos();
    const QPointF translation = (1.0 - shift.scale) * output.center() + shift.offset + (shift.scale - 1.0) * position
        + shift.scale * QPointF(data.xTranslation(), data.yTranslation());
    data.setXScale(shift.scale * data.xScale());
    data.setYScale(shift.scale * data.yScale());
    data.setXTranslation(translation.x());
    data.setYTranslation(translation.y());
    paint.mask = static_cast<int>(static_cast<unsigned>(paint.mask) | static_cast<unsigned>(KWin::Effect::PAINT_WINDOW_TRANSFORMED));
    return true;
}

void CanvasRenderer::checkDesktops()
{
    const Config::OverviewEffects &looks = m_looks;
    const bool needed = looks.backdrop.enabled || looks.shadows.enabled || looks.ambient.enabled
        || (looks.vignette.enabled && !looks.vignette.overWindows);
    if (!needed) {
        return;
    }
    for (auto pass = m_passes.constBegin(); pass != m_passes.constEnd(); ++pass) {
        if (!m_warnedDesktops.contains(pass.key()) && !m_backdrops.values().contains(pass.key())) {
            m_warnedDesktops.insert(pass.key());
            qCWarning(lcKonveyor) << "konveyor: output" << pass.key()
                                  << "has no desktop window, so its overview backdrop, shadows and ambient are not drawn";
        }
    }
}

void CanvasRenderer::windowPainted(KWin::EffectWindow *window, const OverlayTarget &target)
{
    if (!m_engaged) {
        return;
    }
    const auto backdrop = m_backdrops.constFind(window);
    if (backdrop != m_backdrops.constEnd()) {
        const QString &output = *backdrop;
        if (!m_backdropsDone.contains(output)) {
            m_backdropsDone.insert(output);
            const Pass &pass = *m_passes.constFind(output);
            paintBackdrop(clippedTo(target, pass.stack.geometry), pass, window);
            if (!m_sceneAnchors.contains(output)) {
                runScene(target, output);
            }
        }
        return;
    }
    for (auto anchor = m_sceneAnchors.constBegin(); anchor != m_sceneAnchors.constEnd(); ++anchor) {
        if (*anchor == window) {
            runScene(target, anchor.key());
        }
    }
}

void CanvasRenderer::runScene(const OverlayTarget &target, const QString &output)
{
    const auto pass = m_passes.constFind(output);
    if (pass == m_passes.constEnd() || m_scenesDone.contains(output)) {
        return;
    }
    m_scenesDone.insert(output);
    paintScene(clippedTo(target, pass->stack.geometry), *pass);
}

void CanvasRenderer::paintBackdrop(const OverlayTarget &target, const Pass &pass, KWin::EffectWindow *desktop)
{
    const Config::OverviewBackdropLook &look = m_looks.backdrop;
    const double ramp = pass.ramps.backdrop;
    if (look.enabled && !m_backdropBroken) {
        const double blur = look.blur > 0.0 ? std::min(1.0, (look.blur + 0.25 * pass.ramps.depth) * ramp) : 0.0;
        const OverlayBackdrop backdrop {shifted(pass.stack.geometry, pass.shift), blur, 1.0 - m_dim * pass.frame.t,
            1.0 - look.desaturate * ramp, colourOf(look.tint), look.tintStrength * ramp};
        if ((blur > 0.0 || backdrop.tintAlpha > 0.0) && !m_painter.blurredWallpaper(target, desktop, backdrop)) {
            m_backdropBroken = true;
            qCWarning(lcKonveyor) << "konveyor: the overview backdrop blur failed on output" << pass.stack.output
                                  << "and stays off until the overview effects are configured again";
        }
    }
    paintAmbient(target, pass);
    if (!m_looks.vignette.overWindows) {
        paintVignette(target, pass);
    }
    paintShadows(target, pass);
}

void CanvasRenderer::paintScene(const OverlayTarget &target, const Pass &pass)
{
    if (m_looks.vignette.overWindows) {
        paintVignette(target, pass);
    }
}

void CanvasRenderer::paintAmbient(const OverlayTarget &target, const Pass &pass)
{
    const Config::OverviewAmbient &ambient = m_looks.ambient;
    if (!ambient.enabled || pass.ramps.ambient <= 0.0) {
        return;
    }
    m_painter.ambient(target,
        {pass.stack.geometry, Layout::wallpaperPan(pass.stack, pass.frame.view), seconds(), ambient.style, ambient.density, ambient.speed,
            ambient.size, ambient.twinkle, colourOf(ambient.color), ambient.opacity * pass.ramps.ambient});
}

void CanvasRenderer::paintVignette(const OverlayTarget &target, const Pass &pass)
{
    const Config::OverviewVignette &vignette = m_looks.vignette;
    if (!vignette.enabled || pass.ramps.backdrop <= 0.0) {
        return;
    }
    const double strength = vignette.strength * pass.ramps.backdrop * (1.0 + 0.3 * pass.ramps.depth);
    m_painter.vignette(
        target, {pass.stack.geometry, strength, vignette.radius, vignette.softness, vignette.shape, colourOf(vignette.color)});
}

void CanvasRenderer::paintShadows(const OverlayTarget &target, const Pass &pass)
{
    const Config::OverviewShadows &shadows = m_looks.shadows;
    if (!shadows.enabled || pass.ramps.windows <= 0.0) {
        return;
    }
    const bool lifts = m_looks.hover.enabled && m_looks.hover.lift > 0.0;
    for (const Placement &placement : m_placements) {
        if (!placement.visible || placement.output != pass.stack.output) {
            continue;
        }
        const double lift = lifts ? m_motion.lift(placement.id) : 0.0;
        const QRectF rect = placement.screen.translated(0.0, shadows.offset * (1.0 + lift));
        m_painter.glow(target,
            {rect, scaled(placement.radius, placement.zoom), shadows.radius * (1.0 + 0.6 * lift), QColor(Qt::black),
                shadows.strength * pass.ramps.windows, true, placement.clip});
    }
}

}
