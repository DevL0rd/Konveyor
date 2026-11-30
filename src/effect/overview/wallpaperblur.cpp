#include "overview/wallpaperblur.h"

#include "config/log.h"
#include "overview/overlaydraw.h"
#include "overview/overlayeffectshaders.h"

#include <opengl/glframebuffer.h>
#include <opengl/glshader.h>
#include <opengl/glshadermanager.h>
#include <opengl/gltexture.h>
#include <opengl/glvertexbuffer.h>

#include <QVector2D>

#include <algorithm>

namespace Konveyor
{

namespace
{

enum LevelIndex : std::size_t
{
    Mild,
    Strong,
    Quarter,
    Eighth,
    Sixteenth
};

QSize halved(const QSize &size)
{
    return QSize(std::max(1, (size.width() + 1) / 2), std::max(1, (size.height() + 1) / 2));
}

}

WallpaperBlur::WallpaperBlur() = default;

WallpaperBlur::~WallpaperBlur() = default;

KWin::GLTexture &WallpaperBlur::mild() const
{
    return *m_levels.at(Mild).texture;
}

KWin::GLTexture &WallpaperBlur::strong() const
{
    return *m_levels.at(Strong).texture;
}

const QMatrix4x4 &WallpaperBlur::matrix() const
{
    return m_matrix;
}

bool WallpaperBlur::update(OverlayEffectShaders &shaders, KWin::GLTexture &capture, std::uint64_t generation)
{
    if (generation == m_generation && capture.size() == m_capture) {
        return true;
    }
    KWin::GLShader *down = shaders.shader(EffectShader::BlurDown);
    KWin::GLShader *up = shaders.shader(EffectShader::BlurUp);
    if (!down || !up) {
        return false;
    }
    if (capture.size() != m_capture && !allocate(capture.size())) {
        return false;
    }
    glDisable(GL_BLEND);
    {
        const KWin::ShaderBinder binder(down);
        down->setUniform(KWin::GLShader::IntUniform::Sampler, 0);
        down->setUniform("offset", 1.0f);
        pass(*down, capture, m_levels.at(Mild));
        pass(*down, *m_levels.at(Mild).texture, m_levels.at(Quarter));
        pass(*down, *m_levels.at(Quarter).texture, m_levels.at(Eighth));
        pass(*down, *m_levels.at(Eighth).texture, m_levels.at(Sixteenth));
    }
    {
        const KWin::ShaderBinder binder(up);
        up->setUniform(KWin::GLShader::IntUniform::Sampler, 0);
        up->setUniform("offset", 1.0f);
        pass(*up, *m_levels.at(Quarter).texture, m_levels.at(Mild));
        pass(*up, *m_levels.at(Sixteenth).texture, m_levels.at(Eighth));
        pass(*up, *m_levels.at(Eighth).texture, m_levels.at(Quarter));
        pass(*up, *m_levels.at(Quarter).texture, m_levels.at(Strong));
    }
    m_matrix = capture.matrix(KWin::NormalizedCoordinates);
    m_generation = generation;
    return true;
}

bool WallpaperBlur::allocate(const QSize &capture)
{
    m_capture = QSize();
    m_generation = 0;
    const QSize half = halved(capture);
    const QSize quarter = halved(half);
    const QSize eighth = halved(quarter);
    const std::array<QSize, 5> sizes {half, half, quarter, eighth, halved(eighth)};
    for (std::size_t index = 0; index < m_levels.size(); ++index) {
        Level &level = m_levels.at(index);
        level.framebuffer.reset();
        level.texture = KWin::GLTexture::allocate(GL_RGBA8, sizes.at(index));
        if (level.texture) {
            level.texture->setFilter(GL_LINEAR);
            level.texture->setWrapMode(GL_CLAMP_TO_EDGE);
            level.framebuffer = std::make_unique<KWin::GLFramebuffer>(level.texture.get());
        }
        if (!level.texture || !level.framebuffer->valid()) {
            qCWarning(lcKonveyor) << "overview wallpaper blur could not allocate a level of" << sizes.at(index);
            for (Level &failed : m_levels) {
                failed.framebuffer.reset();
                failed.texture.reset();
            }
            return false;
        }
    }
    m_capture = capture;
    return true;
}

void WallpaperBlur::pass(KWin::GLShader &shader, KWin::GLTexture &from, const Level &to) const
{
    const QSize size = to.texture->size();
    QMatrix4x4 projection;
    projection.ortho(0, size.width(), 0, size.height(), -1, 1);
    shader.setUniform(KWin::GLShader::Mat4Uniform::ModelViewProjectionMatrix, projection);
    shader.setUniform("halfpixel", QVector2D(0.5f / from.size().width(), 0.5f / from.size().height()));
    KWin::GLFramebuffer::pushFramebuffer(to.framebuffer.get());
    from.bind();
    Overlay::quad(QRectF(QPointF(), QSizeF(size)), QRectF(0, 0, 1, 1), QMatrix4x4())->render(GL_TRIANGLES);
    from.unbind();
    KWin::GLFramebuffer::popFramebuffer();
}

}
