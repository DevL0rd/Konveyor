#include "overview/overlayart.h"

#include "config/log.h"

#include <effect/effecthandler.h>
#include <opengl/gltexture.h>

#include <QFontDatabase>
#include <QFontMetricsF>
#include <QImage>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>
#include <utility>

namespace Konveyor
{

namespace
{

constexpr int kLinePixels = 512;
constexpr double kLineRamp = 0.15;
constexpr double kScaleStep = 0.05;
constexpr double kScaleMin = 0.9;
constexpr double kScaleMax = 1.35;
constexpr double kLabelPixels = 14;
constexpr double kKeyPixels = 11;
constexpr double kBadgePixels = 18;
constexpr double kShadowPad = 3;
constexpr double kKeyGap = 8;
constexpr double kKeyPadX = 6;
constexpr double kKeyPadY = 2;
constexpr double kKeyRadius = 4;
constexpr double kBadgePadX = 9;
constexpr double kBadgePadY = 5;
constexpr double kBadgeRadius = 8;

QFont fontOf(double pixels, QFont::Weight weight)
{
    QFont font = QFontDatabase::systemFont(QFontDatabase::GeneralFont);
    font.setPixelSize(std::max(1, static_cast<int>(std::lround(pixels))));
    font.setWeight(weight);
    font.setHintingPreference(QFont::PreferNoHinting);
    return font;
}

QFont labelFont(double k)
{
    return fontOf(kLabelPixels * k, QFont::DemiBold);
}

QFont keyFont(double k)
{
    return fontOf(kKeyPixels * k, QFont::Medium);
}

QFont badgeFont(double k)
{
    return fontOf(kBadgePixels * k, QFont::Bold);
}

QSizeF keySize(const QString &shortcut, double k)
{
    const QFontMetricsF metrics(keyFont(k));
    return QSizeF(std::ceil(metrics.horizontalAdvance(shortcut) + 2 * kKeyPadX * k), std::ceil(metrics.height() + 2 * kKeyPadY * k));
}

QString colorKey(const QColor &color)
{
    return color.name(QColor::HexArgb);
}

void shadowedText(QPainter &painter, const QRectF &rect, const QString &text, const QColor &ink, double k)
{
    const double step = std::max(0.75, k);
    const std::pair<QPointF, double> layers[] = {{{0, step}, 0.38}, {{-step, step}, 0.12}, {{step, step}, 0.12}, {{0, 2 * step}, 0.14}};
    for (const auto &[offset, alpha] : layers) {
        painter.setPen(QColor(0, 0, 0, static_cast<int>(alpha * 255)));
        painter.drawText(rect.translated(offset), Qt::AlignLeft | Qt::AlignVCenter, text);
    }
    painter.setPen(ink);
    painter.drawText(rect, Qt::AlignLeft | Qt::AlignVCenter, text);
}

}

OverlayArt::OverlayArt() = default;

OverlayArt::~OverlayArt()
{
    release();
}

double OverlayArt::artScale(double zoom)
{
    const double raw = std::clamp(0.75 + 0.75 * zoom, kScaleMin, kScaleMax);
    return std::round(raw / kScaleStep) * kScaleStep;
}

QSizeF OverlayArt::labelSize(const LabelLook &look)
{
    const double pad = kShadowPad * look.k;
    const QFontMetricsF metrics(labelFont(look.k));
    double width = look.text.isEmpty() ? 0.0 : metrics.horizontalAdvance(look.text);
    double height = look.text.isEmpty() ? 0.0 : metrics.height();
    if (!look.shortcut.isEmpty()) {
        const QSizeF key = keySize(look.shortcut, look.k);
        width += (look.text.isEmpty() ? 0.0 : kKeyGap * look.k) + key.width();
        height = std::max(height, key.height());
    }
    return QSizeF(std::ceil(width + 2 * pad), std::ceil(height + 2 * pad));
}

QSizeF OverlayArt::badgeSize(const BadgeLook &look)
{
    const QFontMetricsF metrics(badgeFont(look.k));
    const double height = metrics.height() + 2 * kBadgePadY * look.k;
    const double width = std::max(height, metrics.horizontalAdvance(look.code.toUpper()) + 2 * kBadgePadX * look.k);
    const double pad = 2 * kShadowPad * look.k;
    return QSizeF(std::ceil(width + pad), std::ceil(height + pad));
}

KWin::GLTexture *OverlayArt::line(const QColor &color)
{
    return cached(QStringLiteral("line:") + colorKey(color), QSize(kLinePixels, 1), 1.0, [&color](QPainter &painter) {
        for (int x = 0; x < kLinePixels; ++x) {
            const double t = (x + 0.5) / kLinePixels;
            const double edge = std::clamp(std::min(t, 1.0 - t) / kLineRamp, 0.0, 1.0);
            QColor shade = color;
            shade.setAlphaF(color.alphaF() * edge * edge * (3.0 - 2.0 * edge));
            painter.fillRect(QRectF(x, 0, 1, 1), shade);
        }
    });
}

KWin::GLTexture *OverlayArt::label(const LabelLook &look, double scale)
{
    const QSizeF size = labelSize(look);
    const QSize pixels(static_cast<int>(std::ceil(size.width() * scale)), static_cast<int>(std::ceil(size.height() * scale)));
    const QString key = QStringLiteral("label:%1|%2|%3|%4|%5").arg(look.text, look.shortcut, colorKey(look.ink)).arg(look.k).arg(scale);
    return cached(key, pixels, scale, [&look, size](QPainter &painter) {
        const double pad = kShadowPad * look.k;
        const QRectF inner = QRectF(QPointF(), size).adjusted(pad, pad, -pad, -pad);
        double x = inner.left();
        if (!look.shortcut.isEmpty()) {
            const QSizeF keySized = keySize(look.shortcut, look.k);
            const QRectF chip(QPointF(x, inner.center().y() - keySized.height() / 2.0), keySized);
            const double radius = kKeyRadius * look.k;
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(0, 0, 0, 90));
            painter.drawRoundedRect(chip.translated(0, look.k), radius, radius);
            painter.setBrush(QColor(255, 255, 255, 46));
            painter.setPen(QPen(QColor(255, 255, 255, 92), std::max(1.0, look.k)));
            painter.drawRoundedRect(chip.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
            painter.setFont(keyFont(look.k));
            painter.setPen(look.ink);
            painter.drawText(chip, Qt::AlignCenter, look.shortcut);
            x += keySized.width() + kKeyGap * look.k;
        }
        if (!look.text.isEmpty()) {
            painter.setFont(labelFont(look.k));
            shadowedText(painter, QRectF(x, inner.top(), inner.right() - x + pad, inner.height()), look.text, look.ink, look.k);
        }
    });
}

KWin::GLTexture *OverlayArt::badge(const BadgeLook &look, double scale)
{
    const QSizeF size = badgeSize(look);
    const QSize pixels(static_cast<int>(std::ceil(size.width() * scale)), static_cast<int>(std::ceil(size.height() * scale)));
    const QString key = QStringLiteral("badge:%1|%2|%3|%4").arg(look.code, colorKey(look.edge)).arg(look.k).arg(scale);
    return cached(key, pixels, scale, [&look, size](QPainter &painter) {
        const double pad = kShadowPad * look.k;
        const QRectF chip = QRectF(QPointF(), size).adjusted(pad, pad, -pad, -pad);
        const double radius = kBadgeRadius * look.k;
        painter.setPen(Qt::NoPen);
        for (int layer = 3; layer >= 1; --layer) {
            const double grow = layer * look.k;
            painter.setBrush(QColor(0, 0, 0, 22));
            painter.drawRoundedRect(chip.adjusted(-grow, -grow + look.k, grow, grow + look.k), radius + grow, radius + grow);
        }
        painter.setBrush(QColor(22, 24, 29, 232));
        painter.setPen(QPen(look.edge, 1.5 * look.k));
        painter.drawRoundedRect(chip.adjusted(0.75 * look.k, 0.75 * look.k, -0.75 * look.k, -0.75 * look.k), radius, radius);
        painter.setFont(badgeFont(look.k));
        painter.setPen(QColor(Qt::white));
        painter.drawText(chip, Qt::AlignCenter, look.code.toUpper());
    });
}

KWin::GLTexture *OverlayArt::cached(const QString &key, const QSize &pixels, double scale, const std::function<void(QPainter &)> &paint)
{
    const auto found = m_textures.find(key);
    if (found != m_textures.end()) {
        return found->second.get();
    }
    if (pixels.isEmpty()) {
        qCWarning(lcKonveyor) << "konveyor: overlay art has no size for" << key;
        return nullptr;
    }
    QImage image(pixels, QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(scale);
    image.fill(Qt::transparent);
    {
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setRenderHint(QPainter::TextAntialiasing);
        paint(painter);
    }
    std::unique_ptr<KWin::GLTexture> texture = KWin::GLTexture::upload(image);
    if (!texture) {
        qCWarning(lcKonveyor) << "konveyor: an overlay art texture upload failed for" << key;
        return nullptr;
    }
    texture->setFilter(GL_LINEAR);
    texture->setWrapMode(GL_CLAMP_TO_EDGE);
    return m_textures.insert_or_assign(key, std::move(texture)).first->second.get();
}

void OverlayArt::release()
{
    if (m_textures.empty()) {
        return;
    }
    KWin::effects->makeOpenGLContextCurrent();
    m_textures.clear();
}

}
