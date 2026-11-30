#include "overview/canvasrenderer.h"

#include "decorations/decorationlayer.h"
#include "kwin/windowregistry.h"

#include <core/output.h>
#include <core/renderviewport.h>
#include <effect/effecthandler.h>
#include <effect/effectwindow.h>
#include <window.h>

#include <QSet>

#include <cmath>

namespace Konveyor
{

namespace
{

QRectF mapped(const QPointF &anchor, double zoom, const QRectF &real)
{
    return QRectF(anchor + zoom * real.topLeft(), real.size() * zoom);
}

int withFlag(int mask, int flag)
{
    return static_cast<int>(static_cast<unsigned>(mask) | static_cast<unsigned>(flag));
}

QString viewName(const KWin::ScreenPrePaintData &data)
{
    return data.screen ? data.screen->name() : QStringLiteral("all-outputs");
}

int activeRow(const Layout::WorkspaceStack &stack)
{
    return stack.activeIndex - 1;
}

}

CanvasRenderer::CanvasRenderer(OverviewHost &host, const Layout::ZoomModel &zoom)
    : Renderer(host)
    , m_zoom(zoom)
{
    configChanged(host.config());
}

CanvasRenderer::~CanvasRenderer() = default;

void CanvasRenderer::configChanged(const Config::Config &config)
{
    m_dim = config.overview.backdropDim;
    m_indicators = config.overview.offscreenIndicators;
    m_looks = config.overviewEffects;
    m_motion.configure(config.animations, m_looks.hover.enabled || m_looks.depth.enabled, m_looks.selection.glide);
    m_backdropBroken = false;
    m_warnedDesktops.clear();
    if (m_engaged) {
        KWin::effects->addRepaintFull();
    }
}

void CanvasRenderer::screenLocked(bool locked)
{
    if (locked) {
        disengage();
    }
}

void CanvasRenderer::teardown(bool compositorQuitting)
{
    Q_UNUSED(compositorQuitting)
    disengage();
    m_holds.releaseAll();
    m_hooks.releaseAll();
    m_painter.release();
    m_trace.setRecording(false);
}

void CanvasRenderer::prePaintScreen(KWin::ScreenPrePaintData &data, Anim::Duration zoomTime)
{
    if (m_trace.isRecording()) {
        m_trace.beginFrame(viewName(data), zoomTime, m_zoom.state(), KWin::effects->isEffectActive(QStringLiteral("zoom")),
            KWin::effects->activeFullScreenEffect() == &host().effect);
    }
    m_time = zoomTime;
    m_motion.setTime(zoomTime);
    m_motion.select(m_selection);
    m_sceneAnchors.clear();
    m_backdropsDone.clear();
    m_scenesDone.clear();
    rebuild();
    if (m_engaged) {
        data.mask = withFlag(data.mask, KWin::Effect::PAINT_SCREEN_WITH_TRANSFORMED_WINDOWS);
    }
}

void CanvasRenderer::rebuild()
{
    if (std::abs(m_zoom.state().u) <= Layout::ZoomEpsilon) {
        disengage();
        return;
    }
    m_passes.clear();
    m_placements.clear();
    m_backdrops.clear();
    for (const Layout::WorkspaceStack &stack : host().readEngine().workspaceStacks()) {
        addPass(stack);
    }
    if (m_passes.isEmpty()) {
        disengage();
        return;
    }
    if (!std::exchange(m_engaged, true)) {
        m_engagedAt = m_time;
    }
    placeTransients();
    elevateSelection();
    collectBackdrops();
    checkDesktops();
    updateHolds();
}

void CanvasRenderer::addPass(const Layout::WorkspaceStack &stack)
{
    const std::optional<Layout::ZoomFrame> frame = m_zoom.frame(stack.output);
    if (!frame || std::abs(frame->u) <= Layout::ZoomEpsilon) {
        return;
    }
    const Layout::CanvasView view = Layout::canvasView(stack, frame->camera, frame->z);
    Pass pass {stack, Layout::placeCanvas(stack, view, frame->t, activeRow(stack)), {}, {}, Layout::viewRow(stack, view)};
    if (const std::optional<Layout::ZoomLimits> limits = m_zoom.limits()) {
        pass.ramps = Layout::lookRamps(frame->t, frame->u, *limits);
    }
    if (m_looks.backdrop.enabled) {
        pass.shift = Layout::parallaxShift(
            Layout::wallpaperPan(stack, view), stack.geometry.size(), m_looks.backdrop.parallax, pass.ramps.backdrop);
    }
    placeCanvas(*m_passes.insert(stack.output, pass));
}

void CanvasRenderer::placeCanvas(const Pass &pass)
{
    for (const Layout::CanvasWindow &placed : pass.frame.windows) {
        KWin::Window *window = host().windows.windowOf(placed.id);
        if (!window || !window->effectWindow()) {
            continue;
        }
        KWin::EffectWindow *effectWindow = window->effectWindow();
        const std::optional<Layout::WindowState> state = host().readEngine().windowState(placed.id);
        Placement placement;
        placement.output = pass.stack.output;
        placement.id = placed.id;
        placement.row = placed.row;
        placement.rest = placed.screen;
        placement.screen = placed.screen;
        placement.zoom = pass.frame.view.zoom;
        placement.base = effectWindow;
        placement.baseScreen = placed.screen.topLeft();
        placement.anchor = placement.baseScreen - placement.zoom * QPointF(effectWindow->frameGeometry().topLeft());
        placement.painted = mapped(placement.anchor, placement.zoom, effectWindow->expandedGeometry());
        placement.clip = pass.stack.geometry;
        placement.radius = DecorationLayer::radiusFor(window, state ? state->cornerRadius : std::nullopt);
        placement.visible = placed.visible;
        liftPlacement(placement, pass);
        m_placements.insert(effectWindow, placement);
    }
}

void CanvasRenderer::collectBackdrops()
{
    for (KWin::EffectWindow *window : KWin::effects->stackingOrder()) {
        if (window->isDesktop() && window->screen() && m_passes.contains(window->screen()->name())) {
            m_backdrops.insert(window, window->screen()->name());
        }
    }
}

void CanvasRenderer::placeTransients()
{
    for (KWin::EffectWindow *window : KWin::effects->stackingOrder()) {
        if (m_placements.contains(window)) {
            continue;
        }
        KWin::EffectWindow *parent = window->transientFor();
        while (parent && !m_placements.contains(parent)) {
            parent = parent->transientFor();
        }
        if (!parent) {
            continue;
        }
        Placement placement = m_placements.value(parent);
        const QRectF parentScreen = placement.screen;
        placement.painted = mapped(placement.anchor, placement.zoom, window->expandedGeometry());
        placement.screen = mapped(placement.anchor, placement.zoom, window->frameGeometry());
        placement.rest = placement.screen;
        placement.reach = placement.reach.united(placement.painted).united(parentScreen);
        placement.radius = DecorationLayer::radiusFor(window->window(), std::nullopt);
        placement.visible = placement.visible && placement.painted.intersects(placement.clip);
        m_placements.insert(window, placement);
    }
}

void CanvasRenderer::updateHolds()
{
    QSet<KWin::EffectWindow *> held;
    QHash<KWin::EffectWindow *, QRectF> hooked;
    for (auto it = m_placements.constBegin(); it != m_placements.constEnd(); ++it) {
        const Placement &placement = *it;
        if (!placement.visible) {
            continue;
        }
        KWin::EffectWindow *window = it.key();
        const bool hidden = !window->isOnCurrentDesktop();
        if (hidden) {
            held.insert(window);
        }
        if (hidden || !placement.clip.contains(window->expandedGeometry())) {
            hooked.insert(window, placement.painted.intersected(placement.clip));
        }
    }
    m_holds.set(HoldOwner::Overview, held);
    m_hooks.set(HoldOwner::Overview, hooked);
}

void CanvasRenderer::disengage()
{
    m_engaged = false;
    m_passes.clear();
    m_placements.clear();
    m_backdrops.clear();
    m_sceneAnchors.clear();
    releaseElevation();
    m_motion.reset();
    m_holds.release(HoldOwner::Overview);
    m_hooks.release(HoldOwner::Overview);
    m_painter.release();
    m_art.release();
}

void CanvasRenderer::setHints(const std::optional<OverviewHints> &hints)
{
    if (hints == m_hints) {
        return;
    }
    m_hints = hints;
    KWin::effects->addRepaintFull();
}

std::optional<double> CanvasRenderer::fadeOf(KWin::EffectWindow *window) const
{
    if (window->isDesktop() || !window->screen() || window->window()->layer() != KWin::NormalLayer) {
        return std::nullopt;
    }
    if (!window->isNormalWindow() && !window->isDialog()) {
        return std::nullopt;
    }
    const auto pass = m_passes.constFind(window->screen()->name());
    if (pass == m_passes.constEnd()) {
        return std::nullopt;
    }
    return pass->frame.t;
}

void CanvasRenderer::prePaintWindow(KWin::RenderView *view, KWin::EffectWindow *window, KWin::WindowPrePaintData &data)
{
    Q_UNUSED(view)
    if (!m_engaged) {
        return;
    }
    const auto placement = m_placements.constFind(window);
    const auto backdrop = m_backdrops.constFind(window);
    if (placement != m_placements.constEnd()) {
        data.setTransformed();
    } else if (backdrop != m_backdrops.constEnd()) {
        if (m_passes.constFind(*backdrop)->shift.scale != 1.0) {
            data.setTransformed();
        }
        return;
    } else if (fadeOf(window)) {
        data.setTranslucent();
    } else {
        return;
    }
    if (window->window()->layer() == KWin::NormalLayer) {
        m_sceneAnchors.insert(placement != m_placements.constEnd() ? placement->output : window->screen()->name(), window);
    }
}

bool CanvasRenderer::placeWindow(WindowPaint &paint)
{
    if (!m_engaged) {
        tracePaint(paint, paint.viewport.renderRect(), nullptr);
        return true;
    }
    const auto backdrop = m_backdrops.constFind(paint.window);
    if (backdrop != m_backdrops.constEnd()) {
        return placeBackdrop(paint, *m_passes.constFind(*backdrop));
    }
    const auto placement = m_placements.constFind(paint.window);
    if (placement != m_placements.constEnd()) {
        return placeTransformed(paint, *placement);
    }
    if (const std::optional<double> t = fadeOf(paint.window)) {
        return placeFaded(paint, *t);
    }
    return true;
}

bool CanvasRenderer::placeTransformed(WindowPaint &paint, const Placement &placement)
{
    if (!placement.visible || !placement.painted.intersected(placement.clip).intersects(paint.viewport.renderRect())) {
        return false;
    }
    paint.deviceRegion &= paint.viewport.mapToDeviceCoordinatesAligned(KWin::RectF(placement.clip));
    if (paint.deviceRegion.isEmpty()) {
        return false;
    }
    KWin::WindowPaintData &data = paint.data;
    const QPointF position = paint.window->pos();
    const QPointF anchor = placement.baseScreen - placement.zoom * QPointF(placement.base->frameGeometry().topLeft());
    const QPointF translation
        = anchor + (placement.zoom - 1.0) * position + placement.zoom * QPointF(data.xTranslation(), data.yTranslation());
    data.setXScale(placement.zoom * data.xScale());
    data.setYScale(placement.zoom * data.yScale());
    data.setXTranslation(translation.x());
    data.setYTranslation(translation.y());
    paint.mask = withFlag(paint.mask, KWin::Effect::PAINT_WINDOW_TRANSFORMED);
    fadeByDepth(data, placement);
    tracePaint(paint, placement.clip, &placement);
    return true;
}

bool CanvasRenderer::placeFaded(WindowPaint &paint, double t)
{
    const double opacity = 1.0 - t;
    if (opacity <= Layout::ZoomEpsilon) {
        return false;
    }
    paint.data.multiplyOpacity(opacity);
    paint.mask = withFlag(paint.mask, KWin::Effect::PAINT_WINDOW_TRANSLUCENT);
    return true;
}

void CanvasRenderer::tracePaint(const WindowPaint &paint, const QRectF &clip, const Placement *placement)
{
    if (!m_trace.isRecording()) {
        return;
    }
    const std::optional<Layout::WindowId> id = host().windows.idOf(paint.window->window());
    if (!id) {
        return;
    }
    const KWin::WindowPaintData &data = paint.data;
    TracedPaint traced {*id, QPointF(data.xScale(), data.yScale()), QPointF(data.xTranslation(), data.yTranslation()),
        paint.window->frameGeometry(), clip, {}};
    if (placement) {
        traced.canvas = TracedCanvas {placement->row, placement->rest, placement->lift};
    }
    m_trace.paint(traced);
}

QString CanvasRenderer::setTrace(bool on)
{
    m_trace.setRecording(on);
    return {};
}

QJsonDocument CanvasRenderer::trace() const
{
    return m_trace.document();
}

}
