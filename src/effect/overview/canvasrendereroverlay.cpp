#include "overview/canvasrenderer.h"

#include "decorations/decorationlayer.h"
#include "kwin/windowregistry.h"
#include "layout/overview/hints.h"
#include "overview/overviewhit.h"

#include <core/renderviewport.h>
#include <window.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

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
constexpr double kLabelRise = 8;
constexpr double kPulseSeconds = 2.4;

double smoothstep(double low, double high, double x)
{
    const double s = std::clamp((x - low) / (high - low), 0.0, 1.0);
    return s * s * (3.0 - 2.0 * s);
}

double mix(double from, double to, double p)
{
    return from + (to - from) * p;
}

ShownRing mixed(const ShownRing &from, const ShownRing &to, double p)
{
    const QRectF &a = from.canvas;
    const QRectF &b = to.canvas;
    return {to.output,
        QRectF(mix(a.left(), b.left(), p), mix(a.top(), b.top(), p), mix(a.width(), b.width(), p), mix(a.height(), b.height(), p)),
        {mix(from.radius.topLeft, to.radius.topLeft, p), mix(from.radius.topRight, to.radius.topRight, p),
            mix(from.radius.bottomRight, to.radius.bottomRight, p), mix(from.radius.bottomLeft, to.radius.bottomLeft, p)},
        mix(from.lift, to.lift, p)};
}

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
    for (auto pass = m_passes.constBegin(); pass != m_passes.constEnd(); ++pass) {
        runScene(target, pass.key());
    }
    if (!m_selection) {
        m_motion.ringShown(std::nullopt);
    }
    const QRectF viewed = target.viewport.renderRect();
    const RingLook ring = ringLookFrom(host().config(), m_accent);
    for (const Pass &pass : std::as_const(m_passes)) {
        if (pass.frame.t <= Layout::ZoomEpsilon || !pass.stack.geometry.intersects(viewed)) {
            continue;
        }
        paintEdgeGlow(target, pass);
        paintSeparators(target, pass, ring);
        paintDropHint(target, pass, ring);
        paintHoverGlow(target, pass);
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
    const Reveal reveal = revealOf(pass);
    const bool reordering = m_reorder && m_reorder->output == stack.output;
    for (int row = 1; row < stack.workspaces.size(); ++row) {
        const double y = OverviewHits::separatorScreenY(stack, pass.frame.view, row);
        if (y < area.top() || y > area.bottom()) {
            continue;
        }
        const SeparatorGeometry geometry = OverviewHits::separatorGeometry(stack, pass.frame.view, row, y);
        const bool lifted = reordering && m_reorder->row == row;
        const QRectF label = lifted ? QRectF(geometry.label.topLeft(), QSizeF(0, geometry.label.height()))
                                    : paintLabel(target, stack, row, geometry, reveal.label, reveal.shift);
        paintLine(target, geometry, label, ring, reveal, t);
    }
    if (reordering) {
        const double y = OverviewHits::separatorScreenY(stack, pass.frame.view, m_reorder->gap);
        const SeparatorGeometry gap = OverviewHits::separatorGeometry(stack, pass.frame.view, m_reorder->row, y);
        const double width = std::max(ring.width, 2.0);
        const QRectF line(QPointF(gap.left, y - width / 2), QPointF(gap.right, y + width / 2));
        m_painter.shape(target, {line, {width / 2, width / 2, width / 2, width / 2}, 0, 1, ring.color, t, area});
        paintLabel(
            target, stack, m_reorder->row, OverviewHits::separatorGeometry(stack, pass.frame.view, m_reorder->row, m_reorder->y), t, 0.0);
    }
}

CanvasRenderer::Reveal CanvasRenderer::revealOf(const Pass &pass) const
{
    const double t = pass.frame.t;
    if (!m_looks.separators.reveal) {
        return {1.0, -std::numeric_limits<double>::infinity(), std::numeric_limits<double>::infinity(), t, 0.0};
    }
    const QRectF area = pass.stack.workArea;
    const double half = area.width() / 2.0 * smoothstep(0.25, 0.85, t);
    const double label = pass.ramps.labels;
    return {smoothstep(0.15, 0.6, t), area.center().x() - half, area.center().x() + half, label, (1.0 - label) * kLabelRise};
}

void CanvasRenderer::paintLine(const OverlayTarget &target, const SeparatorGeometry &geometry, const QRectF &label, const RingLook &ring,
    const Reveal &reveal, double t)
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
    const double opacity = t * reveal.line;
    for (auto [rect, source] : segments) {
        rect.setLeft(std::max(rect.left(), reveal.left));
        rect.setRight(std::min(rect.right(), reveal.right));
        if (rect.width() <= 0 || opacity <= 0) {
            continue;
        }
        m_painter.texture(target, *shadow, {rect.translated(0, width), source, {}, 1, opacity});
        m_painter.texture(target, *light, {rect, source, {}, 1, opacity});
    }
}

QRectF CanvasRenderer::paintLabel(const OverlayTarget &target, const Layout::WorkspaceStack &stack, int row,
    const SeparatorGeometry &geometry, double opacity, double shift)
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
    KWin::GLTexture *texture = opacity > 0 ? m_art.label(look, scale) : nullptr;
    if (texture) {
        m_painter.texture(target, *texture, {rect.translated(0, snapped(shift, scale)), QRectF(0, 0, 1, 1), {}, 1, opacity});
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

std::optional<ShownRing> CanvasRenderer::targetRing(const Pass &pass) const
{
    if (!m_selection) {
        return std::nullopt;
    }
    const auto placed = std::find_if(pass.frame.windows.cbegin(), pass.frame.windows.cend(),
        [this](const Layout::CanvasWindow &window) { return window.id == *m_selection; });
    KWin::Window *window = placed == pass.frame.windows.cend() ? nullptr : host().windows.windowOf(*m_selection);
    if (!window || !window->effectWindow()) {
        return std::nullopt;
    }
    const auto placement = m_placements.constFind(window->effectWindow());
    const std::optional<Layout::WindowState> state = host().readEngine().windowState(*m_selection);
    return ShownRing {pass.stack.output, placed->canvas, DecorationLayer::radiusFor(window, state ? state->cornerRadius : std::nullopt),
        placement == m_placements.constEnd() ? 1.0 : placement->lift};
}

QRectF CanvasRenderer::ringScreen(const Pass &pass, const ShownRing &ring) const
{
    return Layout::liftedRect(Layout::toScreen(pass.stack, pass.frame.view, ring.canvas), ring.lift - 1.0);
}

void CanvasRenderer::paintSelection(const OverlayTarget &target, const Pass &pass, const RingLook &ring)
{
    const std::optional<ShownRing> wanted = ring.width > 0 ? targetRing(pass) : std::nullopt;
    if (!wanted) {
        return;
    }
    ShownRing shown = *wanted;
    const std::optional<ShownRing> &from = m_motion.glideFrom();
    if (const std::optional<double> p = m_motion.glide(); p && from && from->output == shown.output) {
        shown = mixed(*from, shown, *p);
    }
    m_motion.ringShown(shown);
    const double width = ring.width;
    const QRectF rect = ringScreen(pass, shown).adjusted(-width, -width, width, width);
    m_painter.shape(target,
        {rect, grown(shown.radius, pass.frame.view.zoom * shown.lift, width), width, 1, ring.color, pass.frame.t, pass.stack.workArea});
}

void CanvasRenderer::paintHoverGlow(const OverlayTarget &target, const Pass &pass)
{
    const Config::OverviewHover &hover = m_looks.hover;
    if (!hover.enabled || hover.glow <= 0 || pass.ramps.windows <= 0) {
        return;
    }
    const double pulse = hover.pulse && !m_still ? 0.75 + 0.25 * std::sin(2.0 * std::numbers::pi * seconds() / kPulseSeconds) : 1.0;
    const QColor color = colourOf(hover.glowColor);
    for (const Layout::WindowId id : m_motion.lifted()) {
        const double value = m_motion.lift(id);
        KWin::Window *window = host().windows.windowOf(id);
        const auto placement = value > 0 && window ? m_placements.constFind(window->effectWindow()) : m_placements.constEnd();
        if (placement == m_placements.constEnd() || !placement->visible || placement->output != pass.stack.output) {
            continue;
        }
        m_painter.glow(target,
            {placement->screen, grown(placement->radius, placement->zoom, 0), hover.glowRadius, color,
                hover.glow * value * pass.ramps.windows * pulse, false, pass.stack.workArea});
    }
}

void CanvasRenderer::paintEdgeGlow(const OverlayTarget &target, const Pass &pass)
{
    const Config::OverviewEdgeGlow &edge = m_looks.edgeGlow;
    if (!edge.enabled || pass.ramps.windows <= 0) {
        return;
    }
    const QMarginsF over = Layout::overflow(pass.stack, pass.frame.view);
    const QRectF area = pass.stack.workArea;
    const double size = edge.size;
    const QColor color = colourOf(edge.color);
    const std::pair<double, QRectF> sides[] = {
        {over.left(), QRectF(area.left() - size, area.top() - size, size, area.height() + 2 * size)},
        {over.right(), QRectF(area.right(), area.top() - size, size, area.height() + 2 * size)},
        {over.top(), QRectF(area.left() - size, area.top() - size, area.width() + 2 * size, size)},
        {over.bottom(), QRectF(area.left() - size, area.bottom(), area.width() + 2 * size, size)},
    };
    for (const auto &[overflow, strip] : sides) {
        const double alpha = edge.strength * pass.ramps.windows * smoothstep(0, 2 * size, overflow);
        if (alpha > 0) {
            m_painter.glow(target, {strip, {}, size, color, alpha, false, area});
        }
    }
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
