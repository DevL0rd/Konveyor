#include "overview/overviewinput.h"

#include "config/log.h"

#include <effect/effecthandler.h>
#include <effect/effectwindow.h>
#include <input_event.h>

namespace Konveyor
{

namespace
{

constexpr double ChevronMarginPad = 32;
constexpr double RingMarginFactor = 3;

}

OverviewInteraction::OverviewInteraction(OverviewHost &host, const Layout::ZoomModel &zoom, OverviewControls controls)
    : OverviewInput(host)
    , m_zoom(zoom)
    , m_controls(std::move(controls))
    , m_hits(host, zoom)
    , m_pointer(host.effect, *this)
{
    startHints();
}

OverviewInteraction::~OverviewInteraction() = default;

void OverviewInteraction::configChanged(const Config::Config &config)
{
    m_enabled = config.overview.enabled;
    if (!m_enabled) {
        leave();
        resetSelection();
    }
}

void OverviewInteraction::flushed()
{
    if (!m_hits.shown()) {
        leave();
    }
}

void OverviewInteraction::prePaintScreen()
{
    m_follow.reset();
    const bool shown = m_hits.shown();
    if (shown == m_wasShown) {
        return;
    }
    m_wasShown = shown;
    syncMeta();
    if (shown) {
        if (!m_selected) {
            setSelection(host().readEngine().focusedWindow());
        }
    } else {
        resetSelection();
    }
}

void OverviewInteraction::select(Layout::WindowId id)
{
    setSelection(id);
}

void OverviewInteraction::setSelection(std::optional<Layout::WindowId> id)
{
    if (id == m_selected) {
        return;
    }
    m_selected = id;
    KWin::effects->addRepaintFull();
}

void OverviewInteraction::resetSelection()
{
    m_follow.reset();
    setSelection(std::nullopt);
}

void OverviewInteraction::windowRemoved(Layout::WindowId id)
{
    if (m_selected == id) {
        setSelection(std::nullopt);
    }
    if (m_press && m_press->mode == Mode::DragWindow && m_press->hit.window == id) {
        endWindowDrag(true);
        m_press->mode = Mode::Dead;
    }
}

void OverviewInteraction::outputRemoved(const QString &name)
{
    if (m_press && m_press->hit.output == name) {
        leave();
    }
}

void OverviewInteraction::screenLocked(bool locked)
{
    if (locked) {
        leave();
        resetSelection();
        m_keys.clear();
    }
}

void OverviewInteraction::teardown(bool compositorQuitting)
{
    Q_UNUSED(compositorQuitting)
    leave();
    resetSelection();
    m_keys.clear();
}

void OverviewInteraction::leave()
{
    if (m_press && m_press->mode == Mode::DragWindow) {
        endWindowDrag(true);
    }
    if (m_press && m_press->mode == Mode::Pan) {
        endPan();
    }
    if (m_press && m_press->mode == Mode::ReorderRow) {
        endReorder(true);
    }
    m_press.reset();
    dropTouch();
    m_touches.clear();
    if (std::exchange(m_fingerPanning, false)) {
        m_controls.releasePan();
    }
    m_follow.reset();
    m_pointer.release();
    dropHints();
}

double OverviewInteraction::revealMargin() const
{
    return RingMarginFactor * host().config().layout.focusRing.width + ChevronMarginPad;
}

QPointF OverviewInteraction::baseCamera(const CanvasPick &pick) const
{
    if (m_follow && m_follow->output == pick.stack.output) {
        return m_follow->camera;
    }
    return m_zoom.cameraGoal(pick.stack.output);
}

void OverviewInteraction::followTo(const QString &output, const QPointF &camera)
{
    m_follow = Follow {output, camera};
    m_controls.follow(output, camera);
}

void OverviewInteraction::moveSelection(Layout::Direction direction)
{
    const std::optional<Layout::WindowId> from = m_selected ? m_selected : host().readEngine().focusedWindow();
    if (!from) {
        return;
    }
    for (const Layout::WorkspaceStack &stack : host().readEngine().workspaceStacks()) {
        std::optional<CanvasPick> pick = m_hits.pickOf(stack.output);
        if (!pick || !m_hits.placed(*pick, *from)) {
            continue;
        }
        const std::optional<Layout::WindowId> next = Layout::neighbour(pick->frame, *from, direction);
        if (!next) {
            return;
        }
        setSelection(next);
        pick->view.camera = baseCamera(*pick);
        followTo(stack.output, Layout::revealCamera(pick->stack, pick->view, m_hits.placed(*pick, *next)->canvas, revealMargin()));
        return;
    }
}

bool OverviewInteraction::forWindow(
    Layout::WindowId id, const std::function<void(const Layout::WorkspaceStack &, const Layout::CanvasWindow &)> &use)
{
    for (const Layout::WorkspaceStack &stack : host().readEngine().workspaceStacks()) {
        const std::optional<CanvasPick> pick = m_hits.pickOf(stack.output);
        if (!pick) {
            continue;
        }
        if (const std::optional<Layout::CanvasWindow> placed = m_hits.placed(*pick, id)) {
            use(stack, *placed);
            return true;
        }
    }
    return false;
}

void OverviewInteraction::zoomAroundSelection(int direction)
{
    if (!m_selected) {
        return;
    }
    forWindow(*m_selected, [this, direction](const Layout::WorkspaceStack &stack, const Layout::CanvasWindow &placed) {
        m_follow.reset();
        m_controls.zoomStep(direction, Layout::ZoomFocus {stack.output, placed.screen.center()});
    });
}

void OverviewInteraction::landOnSelection()
{
    if (!m_selected) {
        m_controls.closeToReturn();
        return;
    }
    const bool landed = forWindow(*m_selected, [this](const Layout::WorkspaceStack &stack, const Layout::CanvasWindow &placed) {
        m_controls.zoomInto({stack.output, placed.row}, m_selected);
    });
    if (!landed) {
        qCWarning(lcKonveyor) << "konveyor: the selected window" << *m_selected
                              << "is on no workspace, so the overview closes to its return target";
        m_controls.closeToReturn();
    }
}

void OverviewInteraction::hover(const QPointF &position)
{
    const std::optional<OverviewHit> hit = m_hits.hit(position);
    if (hit && hit->kind == HitKind::Window) {
        setSelection(hit->window);
    }
}

void OverviewInteraction::panByChevron(const OverviewHit &hit)
{
    const std::optional<CanvasPick> pick = m_hits.pickOf(hit.output);
    if (!pick || !hit.side) {
        return;
    }
    constexpr double ViewFraction = 0.8;
    const QSizeF view = pick->stack.workArea.size() * (ViewFraction / pick->view.zoom);
    QPointF camera = baseCamera(*pick);
    switch (*hit.side) {
    case Layout::EdgeSide::Left:
        camera.rx() -= view.width();
        break;
    case Layout::EdgeSide::Right:
        camera.rx() += view.width();
        break;
    case Layout::EdgeSide::Top:
        camera.ry() -= view.height();
        break;
    case Layout::EdgeSide::Bottom:
        camera.ry() += view.height();
        break;
    }
    followTo(hit.output, camera);
}

void OverviewInteraction::click(const OverviewHit &hit)
{
    switch (hit.kind) {
    case HitKind::Window:
        m_controls.zoomInto({hit.output, hit.row}, hit.window);
        break;
    case HitKind::Canvas:
        m_controls.zoomInto({hit.output, hit.row}, std::nullopt);
        break;
    case HitKind::Chevron:
        panByChevron(hit);
        break;
    case HitKind::Separator:
    case HitKind::Overlay:
        break;
    }
}

}
