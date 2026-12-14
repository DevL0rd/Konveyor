#include "overview/minimap.h"

#include "config/log.h"

#include <core/output.h>
#include <core/renderviewport.h>
#include <effect/effecthandler.h>
#include <effect/effectwindow.h>

#include <algorithm>
#include <cmath>

namespace Konveyor
{

namespace
{

constexpr double kOutlineAlpha = 0.15;
constexpr double kShadowAlpha = 0.35;
constexpr double kShadowDrop = 4;
constexpr double kShadowFeather = 24;
constexpr double kWindowFillAlpha = 0.12;
constexpr double kWindowOutlineWidth = 1.5;
constexpr double kRingWidth = 1.5;
constexpr double kSeparatorAlpha = 0.5;
constexpr double kSeparatorShadowAlpha = 0.3;

Config::CornerRadius scaled(const Config::CornerRadius &radius, double scale, double grow = 0)
{
    return {
        radius.topLeft * scale + grow, radius.topRight * scale + grow, radius.bottomRight * scale + grow, radius.bottomLeft * scale + grow};
}

QPointF wallpaperPoint(const QRectF &output, const Layout::WallpaperShift &shift, QPointF point)
{
    const QPointF centre = output.center();
    const QPointF wallpaper = centre + (point - centre - shift.offset) / shift.scale - output.topLeft();
    return {wallpaper.x() / output.width(), wallpaper.y() / output.height()};
}

QRectF wallpaperSource(const QRectF &output, const QRectF &workArea, const Layout::WallpaperShift &shift, const QRectF &rect, double t)
{
    const double fill = std::max(rect.width() / output.width(), rect.height() / output.height());
    const double width = rect.width() / (fill * output.width());
    const double height = rect.height() / (fill * output.height());
    const QRectF fitted((1.0 - width) / 2.0, (1.0 - height) / 2.0, width, height);
    const QRectF grown(wallpaperPoint(output, shift, workArea.topLeft()), wallpaperPoint(output, shift, workArea.bottomRight()));
    return Layout::morphRect(fitted, grown, t);
}

QRectF cardRect(const QRectF &output, const Layout::WallpaperShift &shift, const QRectF &rect, const QRectF &source)
{
    const auto onCard = [&](QPointF point) {
        const QPointF normal = wallpaperPoint(output, shift, point);
        return QPointF(rect.left() + (normal.x() - source.left()) / source.width() * rect.width(),
            rect.top() + (normal.y() - source.top()) / source.height() * rect.height());
    };
    return {onCard(output.topLeft()), onCard(output.bottomRight())};
}

double shownScale(const KWin::EffectWindow *window, const QRectF &rect)
{
    const double width = window ? window->frameGeometry().width() : 0.0;
    return width > 0.0 ? rect.width() / width : 0.0;
}

}

void StackMinimap::paintOverlay(const OverlayTarget &target)
{
    if (!m_map || !m_painter.load()) {
        return;
    }
    const bool onHost = QRectF(target.viewport.renderRect()).intersects(m_map->workArea);
    if (onHost || m_map->expanding) {
        draw(target, *m_map, onHost);
    }
}

void StackMinimap::draw(const OverlayTarget &target, const Map &map, bool onHost)
{
    const QColor text = m_accent.colorFor(Config::ColorSource::SystemWindowText);
    const Look look {ringLookFrom(host().config(), m_accent).color, text, colorOf(host().config().layout.border.inactive)};
    KWin::EffectWindow *desktop = onHost ? desktopOf(map.layout.output) : nullptr;
    KWin::GLTexture *wallpaper = desktop ? m_painter.wallpaper(target, desktop) : nullptr;
    const Backdrop backdrop {wallpaper, desktop, desktop ? QRectF(desktop->frameGeometry()) : QRectF()};
    if (onHost) {
        drawBackground(target, map, backdrop, text);
        drawSeparators(target, map);
    }
    drawCopies(target, map, look);
    if (!onHost) {
        return;
    }
    if (!map.expanding) {
        drawRing(target, map, look);
    }
    drawHint(target, map);
    drawRowKeys(target, map);
}

KWin::EffectWindow *StackMinimap::desktopOf(const QString &output)
{
    for (KWin::EffectWindow *window : KWin::effects->stackingOrder()) {
        if (window->isDesktop() && window->screen() && window->screen()->name() == output) {
            m_reportedNoDesktop.remove(output);
            return window;
        }
    }
    if (!m_reportedNoDesktop.contains(output)) {
        m_reportedNoDesktop.insert(output);
        qCWarning(lcKonveyor) << "konveyor: the minimap finds no desktop window on" << output << "so it has no wallpaper background";
    }
    return nullptr;
}

void StackMinimap::drawBackground(const OverlayTarget &target, const Map &map, const Backdrop &backdrop, const QColor &text)
{
    const double opacity = Layout::morphOpacity(map.t);
    if (opacity <= 0.0) {
        return;
    }
    const double progress = Layout::morphProgress(map.t);
    const QRectF rect = Layout::morphRect(map.layout.rect, map.workArea, progress);
    const QRectF shadow = rect.translated(0, kShadowDrop);
    const double reach = kShadowFeather;
    m_painter.shape(target,
        {shadow, map.radius, 0, kShadowFeather, QColor(Qt::black), kShadowAlpha * (1.0 - progress),
            shadow.adjusted(-reach, -reach, reach, reach)});
    if (backdrop.texture && !drawCard(target, map, backdrop, rect, opacity)) {
        const QRectF source = wallpaperSource(backdrop.geometry, map.workArea, map.look.wallpaper, rect, progress);
        m_painter.texture(target, *backdrop.texture, {rect, source, map.radius, 1.0 - m_dim * map.look.shown, opacity});
    }
    m_painter.shape(target, {rect, map.radius, 1, 1, text, kOutlineAlpha * opacity, rect});
}

bool StackMinimap::drawCard(const OverlayTarget &target, const Map &map, const Backdrop &backdrop, const QRectF &rect, double opacity)
{
    const Config::OverviewEffects &looks = host().config().overviewEffects;
    const Layout::LookRamps &ramps = map.look.ramps;
    const bool backdropOn = looks.backdrop.enabled && !m_cardBroken;
    const double blur
        = backdropOn && looks.backdrop.blur > 0.0 ? std::min(1.0, (looks.backdrop.blur + 0.25 * ramps.depth) * ramps.backdrop) : 0.0;
    const double desaturate = backdropOn ? looks.backdrop.desaturate * ramps.backdrop : 0.0;
    const double tint = backdropOn ? looks.backdrop.tintStrength * ramps.backdrop : 0.0;
    const double shade
        = looks.vignette.enabled && !m_cardBroken ? looks.vignette.strength * ramps.backdrop * (1.0 + 0.3 * ramps.depth) : 0.0;
    if (blur <= 0.0 && desaturate <= 0.0 && tint <= 0.0 && shade <= 0.0) {
        return false;
    }
    const double progress = Layout::morphProgress(map.t);
    const QRectF source = wallpaperSource(backdrop.geometry, map.workArea, map.look.wallpaper, rect, progress);
    const QRectF output = Layout::morphRect(cardRect(backdrop.geometry, map.look.wallpaper, rect, source), backdrop.geometry, progress);
    const OverlayVignette vignette {
        output, shade, looks.vignette.radius, looks.vignette.softness, looks.vignette.shape, colorOf(looks.vignette.color)};
    const OverlayCard card {rect, source, map.radius, opacity, blur, 1.0 - m_dim * map.look.shown, 1.0 - desaturate,
        colorOf(looks.backdrop.tint), tint, vignette};
    if (m_painter.wallpaperCard(target, backdrop.window, card)) {
        return true;
    }
    m_cardBroken = true;
    qCWarning(lcKonveyor) << "konveyor: the minimap could not draw its overview backdrop, so it shows the plain wallpaper until the "
                             "effects are configured again";
    return false;
}

void StackMinimap::drawSeparators(const OverlayTarget &target, const Map &map)
{
    if (map.expanding) {
        return;
    }
    QColor light(Qt::white);
    light.setAlphaF(kSeparatorAlpha);
    KWin::GLTexture *line = m_art.line(light);
    KWin::GLTexture *shadow = m_art.line(QColor(0, 0, 0, static_cast<int>(kSeparatorShadowAlpha * 255)));
    if (!line || !shadow) {
        return;
    }
    const double scale = target.viewport.scale();
    const double width = 1.0;
    for (const QLineF &segment : map.layout.separators) {
        const double top = std::round((segment.y1() - width / 2) * scale) / scale;
        const QRectF rect(QPointF(segment.x1(), top), QPointF(segment.x2(), top + width));
        m_painter.texture(target, *shadow, {rect.translated(0, width), QRectF(0, 0, 1, 1), {}, 1, 1});
        m_painter.texture(target, *line, {rect, QRectF(0, 0, 1, 1), {}, 1, 1});
    }
}

void StackMinimap::drawRowKeys(const OverlayTarget &target, const Map &map)
{
    const double opacity = 1.0 - map.t;
    if (opacity <= 0.0) {
        return;
    }
    const QList<RowKey> labels = map.keys + map.reach;
    for (const RowKey &key : labels) {
        if (KWin::GLTexture *texture = m_art.label(key.look, target.viewport.scale())) {
            m_painter.texture(target, *texture, {key.rect, QRectF(0, 0, 1, 1), {}, 1, opacity});
        }
    }
}

void StackMinimap::drawCopies(const OverlayTarget &target, const Map &map, const Look &look)
{
    const double t = map.t;
    const bool live = m_windows == Config::MinimapWindows::Live;
    const double opacity = live || !map.expanding ? 1.0 : Layout::morphOpacity(t);
    if (opacity <= 0.0) {
        return;
    }
    const double progress = Layout::morphProgress(t);
    const QRectF clip = Layout::morphRect(map.layout.rect, map.workArea, progress);
    for (const Copy &copy : map.copies) {
        const QRectF rect = Layout::morphRect(copy.from, copy.to, progress);
        if (!rect.intersects(clip)) {
            continue;
        }
        if (live) {
            m_painter.window(target, copy.window, rect, clip, opacity);
            continue;
        }
        const Config::CornerRadius radius = scaled(copy.radius, shownScale(copy.window, rect));
        m_painter.shape(target, {rect, radius, 0, 1, look.fill, kWindowFillAlpha * opacity, clip});
        const QColor outline = copy.id == map.focus ? look.ring : look.outline;
        if (outline.isValid()) {
            m_painter.shape(target, {rect, radius, kWindowOutlineWidth, 1, outline, opacity, clip});
        }
    }
}

void StackMinimap::drawRing(const OverlayTarget &target, const Map &map, const Look &look)
{
    if (!map.focus) {
        return;
    }
    const auto copy = std::ranges::find(map.copies, *map.focus, &Copy::id);
    if (copy == map.copies.cend()) {
        return;
    }
    const QRectF rect = copy->from.adjusted(-kRingWidth, -kRingWidth, kRingWidth, kRingWidth);
    m_painter.shape(
        target, {rect, scaled(map.radius, shownScale(copy->window, copy->from), kRingWidth), kRingWidth, 1, look.ring, 1, map.layout.rect});
}

void StackMinimap::drawHint(const OverlayTarget &target, const Map &map)
{
    const double opacity = 1.0 - map.t;
    if (!m_showHint || opacity <= 0.0) {
        return;
    }
    KWin::GLTexture *texture = m_hint.texture(target.viewport.scale());
    if (texture) {
        const QRectF anchor = Layout::morphRect(map.layout.rect, map.workArea, Layout::morphProgress(map.t));
        m_painter.texture(target, *texture, {hintRect(anchor), QRectF(0, 0, 1, 1), {}, 1, opacity});
    }
}

QColor StackMinimap::colorOf(const Config::Paint &paint) const
{
    if (!paint.isSet()) {
        return {};
    }
    if (paint.gradient) {
        return paint.gradient->from;
    }
    if (paint.source != Config::ColorSource::Explicit) {
        return m_accent.colorFor(paint.source);
    }
    return paint.color;
}

}
