#include "overview/minimaphint.h"

#include "config/loader.h"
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

QFont hintFont()
{
    return QFontDatabase::systemFont(QFontDatabase::SmallestReadableFont);
}

bool opensOverview(const Config::Bind &bind)
{
    return bind.trigger == Config::BindTrigger::Key
        && (bind.action.name == QLatin1String("toggle-overview") || bind.action.name == QLatin1String("open-overview"));
}

}

QString minimapHintText(const Config::Config &config)
{
    const auto bind = std::ranges::find_if(config.binds, opensOverview);
    if (bind == config.binds.cend()) {
        return QStringLiteral("Click for overview");
    }
    return QStringLiteral("%1  Overview").arg(Config::bindKeyLabel(*bind));
}

MinimapHint::MinimapHint() = default;

MinimapHint::~MinimapHint()
{
    release();
}

void MinimapHint::setLook(const MinimapHintLook &look)
{
    if (look == m_look) {
        return;
    }
    release();
    if (look.text != m_look.text) {
        qCInfo(lcKonveyor) << "konveyor: the minimap hint reads" << look.text;
    }
    m_look = look;
    const QFontMetricsF metrics(hintFont());
    m_size = QSizeF(std::ceil(metrics.horizontalAdvance(look.text) + 2 * kPaddingX), std::ceil(metrics.height() + 2 * kPaddingY));
}

KWin::GLTexture *MinimapHint::texture(double scale)
{
    const auto found = m_textures.find(scale);
    if (found != m_textures.end()) {
        return found->second.get();
    }
    const QSize pixels(static_cast<int>(std::ceil(m_size.width() * scale)), static_cast<int>(std::ceil(m_size.height() * scale)));
    if (pixels.isEmpty()) {
        qCWarning(lcKonveyor) << "minimap hint has no size for" << m_look.text;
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
        painter.setFont(hintFont());
        painter.setPen(m_look.foreground);
        painter.drawText(rect, Qt::AlignCenter, m_look.text);
    }
    std::unique_ptr<KWin::GLTexture> texture = KWin::GLTexture::upload(image);
    if (!texture) {
        qCWarning(lcKonveyor) << "minimap hint texture upload failed for" << m_look.text;
        return nullptr;
    }
    texture->setFilter(GL_LINEAR);
    texture->setWrapMode(GL_CLAMP_TO_EDGE);
    return m_textures.insert_or_assign(scale, std::move(texture)).first->second.get();
}

void MinimapHint::release()
{
    if (m_textures.empty()) {
        return;
    }
    KWin::effects->makeOpenGLContextCurrent();
    m_textures.clear();
}

}
