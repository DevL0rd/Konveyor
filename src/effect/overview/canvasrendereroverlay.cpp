#include "overview/canvasrenderer.h"

#include "decorations/decorationlayer.h"
#include "kwin/windowregistry.h"
#include "overview/overviewhit.h"

#include <core/renderviewport.h>

#include <algorithm>

namespace Konveyor
{

namespace
{

constexpr double kChevronAlpha = 0.6;
constexpr double kChevronThickness = 3;
constexpr double kChevronInset = 32;
constexpr double kChevronSpanMin = 12;
constexpr double kChevronSpanMax = 24;
constexpr double kChevronSpanPerHeight = 1.0 / 45.0;
constexpr double kDropHintFill = 0.25;
constexpr double kSeparatorAlpha = 0.3;
constexpr double kSeparatorWidth = 1;
constexpr double kLabelBackgroundAlpha = 0.85;

Config::CornerRadius grown(const Config::CornerRadius &radius, double zoom, double width)
{
    return {
        radius.topLeft * zoom + width, radius.topRight * zoom + width, radius.bottomRight * zoom + width, radius.bottomLeft * zoom + width};
}

QPointF outward(Layout::EdgeSide side)
{
    switch (side) {
    case Layout::EdgeSide::Left:
        return {-1, 0};
    case Layout::EdgeSide::Right:
        return {1, 0};
    case Layout::EdgeSide::Top:
        return {0, -1};
    case Layout::EdgeSide::Bottom:
        return {0, 1};
    }
    Q_UNREACHABLE();
}

QPointF chevronCentre(const QRectF &area, Layout::EdgeSide side)
{
    const QPointF centre = area.center();
    switch (side) {
    case Layout::EdgeSide::Left:
        return {area.left() + kChevronInset, centre.y()};
    case Layout::EdgeSide::Right:
        return {area.right() - kChevronInset, centre.y()};
    case Layout::EdgeSide::Top:
        return {centre.x(), area.top() + kChevronInset};
    case Layout::EdgeSide::Bottom:
        return {centre.x(), area.bottom() - kChevronInset};
    }
    Q_UNREACHABLE();
}

}

void CanvasRenderer::paintOverlay(const OverlayTarget &target)
{
    if (!m_engaged) {
        return;
    }
    const QRectF viewed = target.viewport.renderRect();
    const RingLook ring = ringLookFrom(host().config(), m_accent);
    for (const Pass &pass : std::as_const(m_passes)) {
        if (pass.frame.t <= Layout::ZoomEpsilon || !pass.stack.geometry.intersects(viewed)) {
            continue;
        }
        paintSeparators(target, pass, ring);
        paintDropHint(target, pass, ring);
        paintSelection(target, pass, ring);
        if (m_indicators) {
            paintChevrons(target, pass);
        }
    }
}

void CanvasRenderer::paintSeparators(const OverlayTarget &target, const Pass &pass, const RingLook &ring)
{
    const Layout::WorkspaceStack &stack = pass.stack;
    const QRectF area = stack.workArea;
    const double t = pass.frame.t;
    const bool reordering = m_reorder && m_reorder->output == stack.output;
    for (int row = 1; row < stack.workspaces.size(); ++row) {
        const double y = OverviewHits::separatorScreenY(stack, pass.frame.view, row);
        if (y < area.top() || y > area.bottom()) {
            continue;
        }
        const QRectF line(area.left(), y - kSeparatorWidth / 2, area.width(), kSeparatorWidth);
        m_painter.shape(target, {line, {}, 0, 1, QColor(Qt::white), kSeparatorAlpha * t, area});
        if (!reordering || m_reorder->row != row) {
            paintLabel(target, stack, row, y, t);
        }
    }
    if (reordering) {
        const double y = OverviewHits::separatorScreenY(stack, pass.frame.view, m_reorder->gap);
        const double width = std::max(ring.width, 2.0);
        m_painter.shape(target, {QRectF(area.left(), y - width / 2, area.width(), width), {}, 0, 1, ring.color, t, area});
        paintLabel(target, stack, m_reorder->row, m_reorder->y, t);
    }
}

void CanvasRenderer::paintLabel(const OverlayTarget &target, const Layout::WorkspaceStack &stack, int row, double y, double opacity)
{
    const QString text = OverviewHits::separatorText(stack.workspaces.at(row));
    std::unique_ptr<TextPill> &label = m_labels[text];
    if (!label) {
        label = std::make_unique<TextPill>();
    }
    QColor background = m_accent.colorFor(Config::ColorSource::SystemWindow);
    background.setAlphaF(kLabelBackgroundAlpha);
    label->setLook({text, m_accent.colorFor(Config::ColorSource::SystemWindowText), background});
    if (KWin::GLTexture *texture = label->texture(target.viewport.scale())) {
        m_painter.texture(target, *texture, {OverviewHits::separatorLabelRect(stack, row, y), QRectF(0, 0, 1, 1), {}, 1, opacity});
    }
}

void CanvasRenderer::paintDropHint(const OverlayTarget &target, const Pass &pass, const RingLook &ring)
{
    if (!pass.stack.dropHint) {
        return;
    }
    const Layout::StackDropHint &hint = *pass.stack.dropHint;
    const QRectF rect = Layout::toScreen(pass.stack, pass.frame.view, Layout::canvasRect(pass.stack, hint.row, hint.frame));
    const QRectF clip = pass.stack.workArea;
    m_painter.shape(target, {rect, {}, 0, 1, ring.color, kDropHintFill * pass.frame.t, clip});
    m_painter.shape(target, {rect, {}, ring.width, 1, ring.color, pass.frame.t, clip});
}

void CanvasRenderer::paintSelection(const OverlayTarget &target, const Pass &pass, const RingLook &ring)
{
    if (!m_selection || ring.width <= 0) {
        return;
    }
    const auto placed = std::find_if(pass.frame.windows.cbegin(), pass.frame.windows.cend(),
        [this](const Layout::CanvasWindow &window) { return window.id == *m_selection; });
    if (placed == pass.frame.windows.cend()) {
        return;
    }
    KWin::Window *window = host().windows.windowOf(*m_selection);
    if (!window) {
        return;
    }
    const std::optional<Layout::WindowState> state = host().readEngine().windowState(*m_selection);
    const Config::CornerRadius radius = DecorationLayer::radiusFor(window, state ? state->cornerRadius : std::nullopt);
    const double width = ring.width;
    const QRectF rect = placed->screen.adjusted(-width, -width, width, width);
    m_painter.shape(target, {rect, grown(radius, pass.frame.view.zoom, width), width, 1, ring.color, pass.frame.t, pass.stack.workArea});
}

void CanvasRenderer::paintChevrons(const OverlayTarget &target, const Pass &pass)
{
    const QRectF area = pass.stack.workArea;
    const double span = std::clamp(area.height() * kChevronSpanPerHeight, kChevronSpanMin, kChevronSpanMax);
    for (const Layout::EdgeSide side : pass.frame.offscreen) {
        const QPointF direction = outward(side);
        const QPointF tip = chevronCentre(area, side) + direction * (span / 4.0);
        m_painter.chevron(target, {tip, direction, span, kChevronThickness, QColor(Qt::white), kChevronAlpha * pass.frame.t});
    }
}

}
