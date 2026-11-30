#include "overview/canvasrenderer.h"

#include "decorations/decorationlayer.h"
#include "kwin/windowregistry.h"
#include "layout/overview/hints.h"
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
constexpr double kLineAlpha = 0.55;
constexpr double kLineShadowAlpha = 0.3;
constexpr double kLineAccent = 0.3;
constexpr double kLineWidth = 1;
constexpr double kLabelGap = 8;
constexpr double kLabelNudge = 1;
constexpr double kBadgeInset = 14;
constexpr double kBadgeDimmed = 0.3;

QColor lineColor(const QColor &accent)
{
    const QColor white(Qt::white);
    QColor mixed = QColor::fromRgbF(white.redF() + (accent.redF() - white.redF()) * kLineAccent,
        white.greenF() + (accent.greenF() - white.greenF()) * kLineAccent, white.blueF() + (accent.blueF() - white.blueF()) * kLineAccent);
    mixed.setAlphaF(kLineAlpha);
    return mixed;
}

double snapped(double value, double scale)
{
    return std::round(value * scale) / scale;
}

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
        paintBadges(target, pass, ring);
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
        const SeparatorGeometry geometry = OverviewHits::separatorGeometry(stack, pass.frame.view, row, y);
        const bool lifted = reordering && m_reorder->row == row;
        const QRectF label
            = lifted ? QRectF(geometry.label.topLeft(), QSizeF(0, geometry.label.height())) : paintLabel(target, stack, row, geometry, t);
        paintLine(target, geometry, label, ring, t);
    }
    if (reordering) {
        const double y = OverviewHits::separatorScreenY(stack, pass.frame.view, m_reorder->gap);
        const SeparatorGeometry gap = OverviewHits::separatorGeometry(stack, pass.frame.view, m_reorder->row, y);
        const double width = std::max(ring.width, 2.0);
        const QRectF line(QPointF(gap.left, y - width / 2), QPointF(gap.right, y + width / 2));
        m_painter.shape(target, {line, {width / 2, width / 2, width / 2, width / 2}, 0, 1, ring.color, t, area});
        paintLabel(target, stack, m_reorder->row, OverviewHits::separatorGeometry(stack, pass.frame.view, m_reorder->row, m_reorder->y), t);
    }
}

void CanvasRenderer::paintLine(
    const OverlayTarget &target, const SeparatorGeometry &geometry, const QRectF &label, const RingLook &ring, double t)
{
    KWin::GLTexture *light = m_art.line(lineColor(ring.color));
    KWin::GLTexture *shadow = m_art.line(QColor(0, 0, 0, static_cast<int>(kLineShadowAlpha * 255)));
    if (!light || !shadow) {
        return;
    }
    const double scale = target.viewport.scale();
    const double width = std::max(kLineWidth, 1.0 / scale);
    const double top = snapped(geometry.y - width / 2, scale);
    const double gap = kLabelGap * geometry.k;
    const double start = std::max(geometry.edge, label.left() - (geometry.label.left() - geometry.left));
    const std::pair<QRectF, QRectF> segments[] = {
        {QRectF(QPointF(start, top), QPointF(label.left() - gap, top + width)), QRectF(0, 0, 0.5, 1)},
        {QRectF(QPointF(label.right() + gap, top), QPointF(geometry.right, top + width)), QRectF(0.5, 0, 0.5, 1)},
    };
    for (const auto &[rect, source] : segments) {
        if (rect.width() <= 0) {
            continue;
        }
        m_painter.texture(target, *shadow, {rect.translated(0, width), source, {}, 1, t});
        m_painter.texture(target, *light, {rect, source, {}, 1, t});
    }
}

QRectF CanvasRenderer::paintLabel(
    const OverlayTarget &target, const Layout::WorkspaceStack &stack, int row, const SeparatorGeometry &geometry, double t)
{
    const Layout::StackWorkspace &workspace = stack.workspaces.at(row);
    LabelLook look {OverviewHits::separatorText(workspace), {}, QColor(255, 255, 255, 240), geometry.k};
    if (m_hints) {
        look.shortcut = Layout::workspaceShortcut(host().config().binds, row, workspace.name).value_or(QString());
    }
    const QSizeF size = OverlayArt::labelSize(look);
    const double scale = target.viewport.scale();
    const double left = std::max(geometry.edge, geometry.label.right() - size.width());
    const QRectF rect(QPointF(snapped(left, scale), snapped(geometry.y - size.height() / 2 - kLabelNudge * geometry.k, scale)), size);
    if (KWin::GLTexture *texture = m_art.label(look, scale)) {
        m_painter.texture(target, *texture, {rect, QRectF(0, 0, 1, 1), {}, 1, t});
    }
    return rect;
}

void CanvasRenderer::paintBadges(const OverlayTarget &target, const Pass &pass, const RingLook &ring)
{
    if (!m_hints) {
        return;
    }
    const double scale = target.viewport.scale();
    const double k = OverlayArt::artScale(pass.frame.view.zoom);
    for (const Layout::CanvasWindow &window : pass.frame.windows) {
        const auto code = m_hints->windows.constFind(window.id);
        if (code == m_hints->windows.constEnd() || !window.screen.intersects(pass.stack.workArea)) {
            continue;
        }
        const BadgeLook look {*code, ring.color, k};
        const QSizeF size = OverlayArt::badgeSize(look);
        const double top = std::max(window.screen.top(), pass.stack.workArea.top()) + kBadgeInset * k;
        const QRectF rect(QPointF(snapped(window.screen.center().x() - size.width() / 2, scale), snapped(top, scale)), size);
        const double opacity = code->startsWith(m_hints->typed) ? 1.0 : kBadgeDimmed;
        if (KWin::GLTexture *texture = m_art.badge(look, scale)) {
            m_painter.texture(target, *texture, {rect, QRectF(0, 0, 1, 1), {}, 1, opacity * pass.frame.t});
        }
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
