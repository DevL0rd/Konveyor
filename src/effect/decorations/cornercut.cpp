#include "decorations/cornercut.h"

#include "config/log.h"
#include "kwin/paintresult.h"

#include <compositor.h>
#include <core/colorspace.h>
#include <core/rendertarget.h>
#include <core/renderviewport.h>
#include <effect/effecthandler.h>
#include <effect/effectwindow.h>
#include <opengl/glframebuffer.h>
#include <opengl/glshader.h>
#include <opengl/glshadermanager.h>
#include <opengl/gltexture.h>
#include <opengl/glvertexbuffer.h>
#include <scene/decorationitem.h>
#include <scene/itemgeometry.h>
#include <scene/itemrenderer.h>
#include <scene/scene.h>
#include <scene/windowitem.h>
#include <window.h>

#include <KDecoration3/Decoration>

#include <QVector3D>
#include <QVector4D>

#include <cmath>

namespace Konveyor
{

CornerCut::CornerCut() = default;

CornerCut::~CornerCut()
{
    for (auto &[window, cut] : m_cuts) {
        show(cut);
    }
    if (m_shader || !m_cuts.empty()) {
        KWin::effects->makeOpenGLContextCurrent();
    }
}

std::optional<KWin::BorderRadius> CornerCut::wanted(const KWin::Window *window, const Layout::WindowState &state)
{
    if (!window->isDecorated() || !state.clipToGeometry || !state.cornerRadius) {
        return std::nullopt;
    }
    const Config::CornerRadius &radius = *state.cornerRadius;
    const KWin::BorderRadius cut(radius.topLeft, radius.topRight, radius.bottomRight, radius.bottomLeft);
    return cut.isNull() ? std::nullopt : std::optional(cut);
}

CornerCut::Retarget CornerCut::retarget(const QHash<KWin::EffectWindow *, KWin::BorderRadius> &cuts)
{
    Retarget result;
    for (auto it = m_cuts.begin(); it != m_cuts.end();) {
        if (it->first->isDeleted() || cuts.contains(it->first)) {
            ++it;
            continue;
        }
        result.dropped.append(it->first);
        show(it->second);
        KWin::effects->makeOpenGLContextCurrent();
        it = m_cuts.erase(it);
    }
    for (auto it = cuts.cbegin(); it != cuts.cend(); ++it) {
        Cut &cut = m_cuts[it.key()];
        if (cut.radius != it.value()) {
            cut.radius = it.value();
            result.changed.append(it.key());
        }
    }
    return result;
}

void CornerCut::forget(KWin::EffectWindow *window)
{
    const auto found = m_cuts.find(window);
    if (found == m_cuts.end()) {
        return;
    }
    show(found->second);
    KWin::effects->makeOpenGLContextCurrent();
    m_cuts.erase(found);
}

bool CornerCut::isEmpty() const
{
    return m_cuts.empty();
}

bool CornerCut::contains(KWin::EffectWindow *window) const
{
    return m_cuts.contains(window);
}

bool CornerCut::load()
{
    if (m_shader) {
        return true;
    }
    if (m_failed) {
        return false;
    }
    m_shader = KWin::ShaderManager::instance()->generateCustomShader(KWin::ShaderTrait::MapTexture | KWin::ShaderTrait::Modulate
        | KWin::ShaderTrait::AdjustSaturation | KWin::ShaderTrait::TransformColorspace | KWin::ShaderTrait::RoundedCorners);
    m_failed = !m_shader;
    if (m_failed) {
        qCWarning(lcKonveyor) << "corner cut shader failed to build, decorated windows are drawn without the clip-to-geometry cut";
    }
    return !m_failed;
}

void CornerCut::show(Cut &cut)
{
    QObject::disconnect(cut.damage);
    if (cut.decoration) {
        cut.decoration->setVisible(true);
    }
    cut.decoration = nullptr;
}

void CornerCut::hold(KWin::EffectWindow *window)
{
    const auto found = m_cuts.find(window);
    if (found == m_cuts.end() || !load()) {
        return;
    }
    Cut &cut = found->second;
    KWin::DecorationItem *decoration = window->windowItem()->decorationItem();
    if (cut.decoration == decoration) {
        return;
    }
    show(cut);
    if (!decoration) {
        return;
    }
    decoration->setVisible(false);
    cut.decoration = decoration;
    cut.damage = QObject::connect(
        window->window()->decoration(), &KDecoration3::Decoration::damaged, decoration, [window, decoration](const QRegion &region) {
            window->addRepaint(KWin::RectF(QRectF(region.boundingRect()).translated(decoration->position())));
        });
}

void CornerCut::release(KWin::EffectWindow *window)
{
    const auto found = m_cuts.find(window);
    if (found != m_cuts.end()) {
        show(found->second);
    }
}

bool CornerCut::capture(Cut &cut, const QSize &size, const QSizeF &frame, const Paint &paint)
{
    if (!cut.texture || cut.texture->size() != size) {
        cut.framebuffer.reset();
        cut.texture = KWin::GLTexture::allocate(GL_RGBA8, size);
        if (!cut.texture) {
            qCWarning(lcKonveyor) << "corner cut could not allocate a title bar texture of" << size;
            return false;
        }
        cut.texture->setFilter(GL_LINEAR);
        cut.texture->setWrapMode(GL_CLAMP_TO_EDGE);
        cut.framebuffer = std::make_unique<KWin::GLFramebuffer>(cut.texture.get());
        if (!cut.framebuffer->valid()) {
            qCWarning(lcKonveyor) << "corner cut could not create a title bar framebuffer of" << size;
            cut.framebuffer.reset();
            cut.texture.reset();
            return false;
        }
    }
    KWin::RenderTarget target(cut.framebuffer.get(), paint.renderTarget.colorDescription());
    const KWin::RenderViewport viewport(KWin::RectF(QPointF(0, 0), frame), paint.viewport.scale(), target, QPoint());
    KWin::ItemRenderer *renderer = KWinPaint::itemRenderer(cut.decoration->scene());
    KWin::GLFramebuffer::pushFramebuffer(cut.framebuffer.get());
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    const bool drawn = KWinPaint::completed([&] {
        return renderer->renderItem(target, viewport, cut.decoration, KWin::Effect::PAINT_WINDOW_TRANSLUCENT, KWin::Region::infinite(),
            KWin::WindowPaintData(), {}, {});
    });
    KWin::GLFramebuffer::popFramebuffer();
    if (!drawn) {
        qCWarning(lcKonveyor) << "corner cut could not draw the title bar of" << cut.decoration;
    }
    return drawn;
}

int CornerCut::upload(const Cut &cut, const QSizeF &frame, double scale)
{
    KWin::WindowQuad quad;
    quad[0] = KWin::WindowVertex(QPointF(0, 0), QPointF(0, 0));
    quad[1] = KWin::WindowVertex(QPointF(frame.width(), 0), QPointF(1, 0));
    quad[2] = KWin::WindowVertex(QPointF(frame.width(), frame.height()), QPointF(1, 1));
    quad[3] = KWin::WindowVertex(QPointF(0, frame.height()), QPointF(0, 1));
    KWin::RenderGeometry geometry;
    geometry.appendWindowQuad(quad, scale);
    geometry.postProcessTextureCoordinates(cut.texture->matrix(KWin::NormalizedCoordinates));

    KWin::GLVertexBuffer *vbo = KWin::GLVertexBuffer::streamingBuffer();
    vbo->reset();
    vbo->setAttribLayout(std::span(KWin::GLVertexBuffer::GLVertex2DLayout), sizeof(KWin::GLVertex2D));
    const auto map = vbo->map<KWin::GLVertex2D>(geometry.size());
    if (!map) {
        return 0;
    }
    geometry.copy(*map);
    vbo->unmap();
    return geometry.count();
}

void CornerCut::bindUniforms(KWin::EffectWindow *window, const Cut &cut, const QSize &size, const Paint &paint)
{
    const double scale = paint.viewport.scale();
    const double opacity = paint.data.opacity() * window->windowItem()->opacity();
    const double rgb = paint.data.brightness() * opacity;
    QMatrix4x4 mvp = paint.viewport.projectionMatrix();
    mvp.translate(std::round(window->x() * scale), std::round(window->y() * scale));
    const auto toXYZ = paint.renderTarget.colorDescription()->containerColorimetry().toXYZ();
    const float halfWidth = static_cast<float>(size.width() * 0.5);
    const float halfHeight = static_cast<float>(size.height() * 0.5);
    m_shader->setUniform(KWin::GLShader::Mat4Uniform::ModelViewProjectionMatrix, mvp * paint.data.toMatrix(scale));
    m_shader->setUniform(KWin::GLShader::Vec4Uniform::ModulationConstant, QVector4D(rgb, rgb, rgb, opacity));
    m_shader->setUniform(KWin::GLShader::FloatUniform::Saturation, paint.data.saturation());
    m_shader->setUniform(KWin::GLShader::Vec3Uniform::PrimaryBrightness, QVector3D(toXYZ(1, 0), toXYZ(1, 1), toXYZ(1, 2)));
    m_shader->setUniform(KWin::GLShader::IntUniform::TextureWidth, cut.texture->width());
    m_shader->setUniform(KWin::GLShader::IntUniform::TextureHeight, cut.texture->height());
    m_shader->setUniform(KWin::GLShader::Vec4Uniform::Box, QVector4D(halfWidth, halfHeight, halfWidth, halfHeight));
    m_shader->setUniform(KWin::GLShader::Vec4Uniform::CornerRadius, cut.radius.scaled(scale).rounded().toVector());
    m_shader->setColorspaceUniforms(
        paint.renderTarget.colorDescription(), paint.renderTarget.colorDescription(), KWin::RenderingIntent::Perceptual);
}

bool CornerCut::drawDecoration(KWin::EffectWindow *window, const Paint &paint)
{
    const auto found = m_cuts.find(window);
    if (found == m_cuts.end() || !found->second.decoration) {
        return true;
    }
    Cut &cut = found->second;
    const double scale = paint.viewport.scale();
    const QSizeF frame = window->frameGeometry().size();
    const QSize size(std::lround(frame.width() * scale), std::lround(frame.height() * scale));
    if (size.isEmpty()) {
        return true;
    }
    if (!capture(cut, size, frame, paint)) {
        return false;
    }
    const int vertices = upload(cut, frame, scale);
    if (vertices == 0) {
        qCWarning(lcKonveyor) << "corner cut could not map a vertex buffer for the title bar of" << window->caption();
        return false;
    }
    const KWin::ShaderBinder binder(m_shader.get());
    bindUniforms(window, cut, size, paint);
    const bool clipping = paint.deviceRegion != KWin::Region::infinite();
    const KWin::Region clipRegion
        = clipping ? paint.viewport.transform().map(paint.deviceRegion, paint.renderTarget.transformedSize()) : KWin::Region::infinite();
    if (clipping) {
        glEnable(GL_SCISSOR_TEST);
    }
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    KWin::GLVertexBuffer *vbo = KWin::GLVertexBuffer::streamingBuffer();
    vbo->bindArrays();
    cut.texture->bind();
    vbo->draw(clipRegion, GL_TRIANGLES, 0, vertices, clipping);
    cut.texture->unbind();
    vbo->unbindArrays();
    glDisable(GL_BLEND);
    if (clipping) {
        glDisable(GL_SCISSOR_TEST);
    }
    return true;
}

}
