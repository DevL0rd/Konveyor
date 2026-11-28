#include "overview/stackrenderer.h"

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

QRectF onActiveCard(
    const Layout::WorkspaceStack &stack, const Layout::StackResult &result, const QRectF &live, double t, const Layout::OverviewLook &look)
{
    const int row = stack.activeIndex - 1;
    const Layout::StackMetrics metrics = Layout::stackMetrics(stack, t, look);
    const QRectF relative = live.translated(-stack.workspaces.at(row).realOrigin);
    return result.view.toGlobal(relative.translated(0, row * metrics.stride));
}

QRectF cardClip(const Layout::WorkspaceStack &stack, const Layout::StackResult &result, int row)
{
    return result.cards.at(row).rect.intersected(stack.geometry);
}

QHash<Layout::WindowId, KWin::EffectWindow *> effectWindowsOf(const WindowRegistry &registry, const Layout::WorkspaceStack &stack)
{
    QHash<Layout::WindowId, KWin::EffectWindow *> windows;
    for (const Layout::StackWorkspace &workspace : stack.workspaces) {
        for (const Layout::WindowId id : workspace.windows) {
            KWin::Window *window = registry.windowOf(id);
            if (window && window->effectWindow()) {
                windows.insert(id, window->effectWindow());
            }
        }
    }
    return windows;
}

int withFlag(int mask, int flag)
{
    return static_cast<int>(static_cast<unsigned>(mask) | static_cast<unsigned>(flag));
}

QString viewName(const KWin::ScreenPrePaintData &data)
{
    return data.screen ? data.screen->name() : QStringLiteral("all-outputs");
}

}

StackRenderer::StackRenderer(OverviewHost &host, const Layout::ZoomModel &zoom)
    : Renderer(host)
    , m_zoom(zoom)
    , m_look(Layout::zoomSettingsFrom(host.config()).look)
{ }

StackRenderer::~StackRenderer() = default;

void StackRenderer::configChanged(const Config::Config &config)
{
    m_look = Layout::zoomSettingsFrom(config).look;
}

void StackRenderer::screenLocked(bool locked)
{
    if (locked) {
        disengage();
    }
}

void StackRenderer::teardown(bool compositorQuitting)
{
    Q_UNUSED(compositorQuitting)
    disengage();
    m_holds.releaseAll();
    m_hooks.releaseAll();
    m_painter.release();
    m_trace.setRecording(false);
}

void StackRenderer::prePaintScreen(KWin::ScreenPrePaintData &data, Anim::Duration zoomTime)
{
    if (m_trace.isRecording()) {
        m_trace.beginFrame(viewName(data), zoomTime, m_zoom.state(), KWin::effects->isEffectActive(QStringLiteral("zoom")),
            KWin::effects->activeFullScreenEffect() == &host().effect);
    }
    rebuild();
    if (m_engaged) {
        data.mask = withFlag(data.mask, KWin::Effect::PAINT_SCREEN_WITH_TRANSFORMED_WINDOWS);
    }
}

void StackRenderer::rebuild()
{
    if (std::abs(m_zoom.state().u) <= Layout::ZoomEpsilon) {
        disengage();
        return;
    }
    m_passes.clear();
    m_placements.clear();
    m_backdrops.clear();
    const QList<Layout::WorkspaceStack> stacks = host().readEngine().workspaceStacks();
    for (const Layout::WorkspaceStack &stack : stacks) {
        addPass(stack);
    }
    if (m_passes.isEmpty()) {
        disengage();
        return;
    }
    m_engaged = true;
    placeTransients();
    collectBackdrops();
    updateHolds();
}

void StackRenderer::addPass(const Layout::WorkspaceStack &stack)
{
    const std::optional<Layout::ZoomFrame> frame = m_zoom.frame(stack.output);
    if (!frame || std::abs(frame->u) <= Layout::ZoomEpsilon) {
        return;
    }
    const QHash<Layout::WindowId, KWin::EffectWindow *> windows = effectWindowsOf(host().windows, stack);
    Layout::WindowFrames frames;
    for (auto it = windows.constBegin(); it != windows.constEnd(); ++it) {
        frames.insert(it.key(), it.value()->frameGeometry());
    }
    const Layout::StackResult result = Layout::computeStack(stack, Layout::viewFor(stack, *frame), frame->t, m_look, frames);
    const Pass &pass = *m_passes.insert(stack.output, {stack, result, frame->t});
    placeStack(pass, windows);
}

void StackRenderer::collectBackdrops()
{
    for (KWin::EffectWindow *window : KWin::effects->stackingOrder()) {
        if (window->isDesktop() && window->screen() && m_passes.contains(window->screen()->name())) {
            m_backdrops.insert(window, window->screen()->name());
        }
    }
}

void StackRenderer::placeStack(const Pass &pass, const QHash<Layout::WindowId, KWin::EffectWindow *> &windows)
{
    for (const Layout::PlacedWindow &placed : pass.result.windows) {
        KWin::EffectWindow *window = windows.value(placed.id);
        const bool sticky = window->isOnAllDesktops();
        const int row = sticky ? pass.stack.activeIndex - 1 : placed.row;
        const QRectF frame = sticky ? onActiveCard(pass.stack, pass.result, placed.live, pass.t, m_look) : placed.painted;
        Placement placement;
        placement.output = pass.stack.output;
        placement.zoom = pass.result.view.zoom;
        placement.anchor = frame.topLeft() - placement.zoom * placed.live.topLeft();
        placement.clip = cardClip(pass.stack, pass.result, row);
        placement.painted = mapped(placement.anchor, placement.zoom, window->expandedGeometry());
        placement.visible = frame.intersects(placement.clip);
        m_placements.insert(window, placement);
    }
}

void StackRenderer::placeTransients()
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
        placement.painted = mapped(placement.anchor, placement.zoom, window->expandedGeometry());
        placement.visible = placement.visible && placement.painted.intersects(placement.clip);
        m_placements.insert(window, placement);
    }
}

void StackRenderer::updateHolds()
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
        const QRectF home = m_passes.value(placement.output).stack.geometry;
        if (hidden || !home.contains(window->expandedGeometry())) {
            hooked.insert(window, placement.painted.intersected(placement.clip));
        }
    }
    m_holds.set(HoldOwner::Overview, held);
    m_hooks.set(HoldOwner::Overview, hooked);
}

void StackRenderer::disengage()
{
    m_engaged = false;
    m_passes.clear();
    m_placements.clear();
    m_backdrops.clear();
    m_holds.release(HoldOwner::Overview);
    m_hooks.release(HoldOwner::Overview);
    m_painter.release();
}

std::optional<double> StackRenderer::fadeOf(KWin::EffectWindow *window) const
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
    return pass->t;
}

void StackRenderer::prePaintWindow(KWin::RenderView *view, KWin::EffectWindow *window, KWin::WindowPrePaintData &data)
{
    Q_UNUSED(view)
    if (!m_engaged) {
        return;
    }
    if (m_placements.contains(window) || m_backdrops.contains(window)) {
        data.setTransformed();
    } else if (fadeOf(window)) {
        data.setTranslucent();
    }
}

bool StackRenderer::placeWindow(WindowPaint &paint)
{
    if (!m_engaged) {
        tracePaint(paint, paint.viewport.renderRect());
        return true;
    }
    const auto backdrop = m_backdrops.constFind(paint.window);
    if (backdrop != m_backdrops.constEnd()) {
        const Pass &pass = m_passes[*backdrop];
        m_painter.paintBackdrop(paint, pass.result, {pass.t, m_look.backdropDim, m_accent.colorFor(Config::ColorSource::SystemAccent)});
        return false;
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

bool StackRenderer::placeTransformed(WindowPaint &paint, const Placement &placement)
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
    const QPointF translation
        = placement.anchor + (placement.zoom - 1.0) * position + placement.zoom * QPointF(data.xTranslation(), data.yTranslation());
    data.setXScale(placement.zoom * data.xScale());
    data.setYScale(placement.zoom * data.yScale());
    data.setXTranslation(translation.x());
    data.setYTranslation(translation.y());
    paint.mask = withFlag(paint.mask, KWin::Effect::PAINT_WINDOW_TRANSFORMED);
    tracePaint(paint, placement.clip);
    return true;
}

bool StackRenderer::placeFaded(WindowPaint &paint, double t)
{
    const double opacity = 1.0 - t;
    if (opacity <= Layout::ZoomEpsilon) {
        return false;
    }
    paint.data.multiplyOpacity(opacity);
    paint.mask = withFlag(paint.mask, KWin::Effect::PAINT_WINDOW_TRANSLUCENT);
    return true;
}

void StackRenderer::tracePaint(const WindowPaint &paint, const QRectF &clip)
{
    if (!m_trace.isRecording()) {
        return;
    }
    const std::optional<Layout::WindowId> id = host().windows.idOf(paint.window->window());
    if (!id) {
        return;
    }
    const KWin::WindowPaintData &data = paint.data;
    m_trace.paint({*id, QPointF(data.xScale(), data.yScale()), QPointF(data.xTranslation(), data.yTranslation()), clip});
}

QString StackRenderer::setTrace(bool on)
{
    m_trace.setRecording(on);
    return {};
}

QJsonDocument StackRenderer::trace() const
{
    return m_trace.document();
}

}
