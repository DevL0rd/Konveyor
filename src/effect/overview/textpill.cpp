#include "overview/textpill.h"

#include "config/log.h"

#include <effect/effecthandler.h>
#include <opengl/gltexture.h>

#include <QFontDatabase>
#include <QFontMetricsF>
#include <QImage>
#include <QPainter>

#include <algorithm>
#include <cmath>
#include <utility>

namespace Konveyor
{

namespace
{

constexpr double kPaddingX = 10;
constexpr double kPaddingY = 5;

QFont pillFont()
{
    return QFontDatabase::systemFont(QFontDatabase::SmallestReadableFont);
}

}

QSizeF textPillSize(const QString &text)
{
    const QFontMetricsF metrics(pillFont());
    return QSizeF(std::ceil(metrics.horizontalAdvance(text) + 2 * kPaddingX), std::ceil(metrics.height() + 2 * kPaddingY));
}

TextPill::TextPill() = default;

TextPill::~TextPill()
{
    release();
}

void TextPill::setLook(const TextPillLook &look)
{
    if (look == m_look) {
        return;
    }
    release();
    m_look = look;
    m_size = textPillSize(look.text);
}

KWin::GLTexture *TextPill::texture(double scale)
{
    const auto found = m_textures.find(scale);
    if (found != m_textures.end()) {
        return found->second.get();
    }
    const QSize pixels(static_cast<int>(std::ceil(m_size.width() * scale)), static_cast<int>(std::ceil(m_size.height() * scale)));
    if (pixels.isEmpty()) {
        qCWarning(lcKonveyor) << "konveyor: a text pill has no size for" << m_look.text;
        return nullptr;
    }
    QImage image(pixels, QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(scale);
    image.fill(Qt::transparent);
    {
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setRenderHint(QPainter::TextAntialiasing);
        const QRectF rect(QPointF(), m_size);
        const double radius = m_size.height() / 2.0;
        painter.setPen(Qt::NoPen);
        painter.setBrush(m_look.background);
        painter.drawRoundedRect(rect, radius, radius);
        painter.setFont(pillFont());
        painter.setPen(m_look.foreground);
        painter.drawText(rect, Qt::AlignCenter, m_look.text);
    }
    std::unique_ptr<KWin::GLTexture> texture = KWin::GLTexture::upload(image);
    if (!texture) {
        qCWarning(lcKonveyor) << "konveyor: a text pill texture upload failed for" << m_look.text;
        return nullptr;
    }
    texture->setFilter(GL_LINEAR);
    texture->setWrapMode(GL_CLAMP_TO_EDGE);
    return m_textures.insert_or_assign(scale, std::move(texture)).first->second.get();
}

void TextPill::release()
{
    if (m_textures.empty()) {
        return;
    }
    KWin::effects->makeOpenGLContextCurrent();
    m_textures.clear();
}

}
