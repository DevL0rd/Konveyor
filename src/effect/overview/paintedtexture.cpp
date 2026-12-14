#include "overview/paintedtexture.h"

#include <opengl/gltexture.h>

#include <QImage>
#include <QPainter>

namespace Konveyor
{

std::unique_ptr<KWin::GLTexture> uploadPainted(const QSize &pixels, double scale, const std::function<void(QPainter &)> &paint)
{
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
    if (texture) {
        texture->setFilter(GL_LINEAR);
        texture->setWrapMode(GL_CLAMP_TO_EDGE);
    }
    return texture;
}

}
