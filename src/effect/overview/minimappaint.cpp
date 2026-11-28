#include "overview/minimap.h"

#include <core/renderviewport.h>
#include <effect/effectwindow.h>

namespace Konveyor
{

namespace
{

constexpr double kBackingAlpha = 0.85;
constexpr double kCardFillAlpha = 0.08;
constexpr double kInactiveOutlineAlpha = 0.2;
constexpr double kOutlineWidth = 2.0;
constexpr double kWindowFillAlpha = 0.12;
constexpr double kWindowOutlineWidth = 1.5;

double lerp(double from, double to, double t)
{
    return from + (to - from) * t;
}

}

void StackMinimap::windowPainted(WindowPaint &paint)
{
    if (m_maps.isEmpty()) {
        return;
    }
    const QRectF renderRect = paint.viewport.renderRect();
    for (const Map &map : std::as_const(m_maps)) {
        if (map.topmost == paint.window && map.bounds.intersects(renderRect) && m_painter.load()) {
            draw(paint, map);
        }
    }
}

void StackMinimap::draw(const WindowPaint &paint, const Map &map)
{
    const double t = map.t;
    const double fade = Layout::morphOpacity(t);
    const double backing = 1.0 - t;
    const double radius = lerp(map.fromRadius, m_look.cardRadius, t);
    const QRectF clip = Layout::morphRect(map.layout.content, map.stack.geometry, t);
    const QColor window = m_accent.colorFor(Config::ColorSource::SystemWindow);
    const QColor text = m_accent.colorFor(Config::ColorSource::SystemWindowText);
    const QColor accent = m_accent.colorFor(Config::ColorSource::SystemAccent);
    const QRectF &rect = map.layout.rect;
    m_painter.shape(paint, {rect, map.fromRadius + m_minimapLook.padding, 0, window, kBackingAlpha * backing, rect});
    for (const CardMorph &card : map.cards) {
        m_painter.shape(paint, {Layout::morphRect(card.from, card.to, t), radius, 0, text, kCardFillAlpha * fade, clip});
    }
    for (const Copy &copy : map.copies) {
        const QRectF card = cardRect(map, copy.row, t).intersected(clip);
        drawCopy(paint, copy, Layout::morphRect(copy.from, copy.to, t), card, radius / 2.0, fade);
    }
    for (const CardMorph &card : map.cards) {
        const QColor outline = card.card.isActive ? accent : text;
        const double alpha = (card.card.isActive ? 1.0 : kInactiveOutlineAlpha) * fade;
        m_painter.shape(paint, {Layout::morphRect(card.from, card.to, t), radius, kOutlineWidth, outline, alpha, clip});
    }
    if (m_showHint) {
        drawHint(paint, map, backing);
    }
}

void StackMinimap::drawCopy(
    const WindowPaint &paint, const Copy &copy, const QRectF &target, const QRectF &clip, double radius, double opacity)
{
    if (m_windows == Config::MinimapWindows::Live) {
        m_painter.window(paint, copy.window, target, clip, opacity);
        return;
    }
    const QColor text = m_accent.colorFor(Config::ColorSource::SystemWindowText);
    m_painter.shape(paint, {target, radius, 0, text, kWindowFillAlpha * opacity, clip});
    const bool focused = host().readEngine().focusedWindow() == copy.id;
    const Config::Layout &layout = host().config().layout;
    const QColor outline = colorOf(focused ? layout.focusRing.active : layout.border.inactive);
    if (outline.isValid()) {
        m_painter.shape(paint, {target, radius, kWindowOutlineWidth, outline, opacity, clip});
    }
}

void StackMinimap::drawHint(const WindowPaint &paint, const Map &map, double opacity)
{
    KWin::GLTexture *texture = m_hint.texture(paint.viewport.scale());
    if (texture) {
        m_painter.texture(paint, *texture, hintRect(map), opacity);
    }
}

QColor StackMinimap::colorOf(const Config::Paint &paint) const
{
    if (paint.gradient) {
        return paint.gradient->from;
    }
    if (paint.source != Config::ColorSource::Explicit) {
        return m_accent.colorFor(paint.source);
    }
    return paint.color;
}

}
