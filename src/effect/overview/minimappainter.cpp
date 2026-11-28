#include "overview/minimappainter.h"

#include "config/log.h"

#include <core/colorspace.h>
#include <core/rendertarget.h>
#include <core/renderviewport.h>
#include <effect/effecthandler.h>
#include <effect/effectwindow.h>
#include <opengl/glshader.h>
#include <opengl/glshadermanager.h>
#include <opengl/gltexture.h>
#include <opengl/glvertexbuffer.h>

#include <QMatrix4x4>
#include <QVector2D>
#include <QVector4D>

#include <algorithm>
#include <array>
#include <cstddef>
#include <span>

namespace Konveyor
{

namespace
{

constexpr const char kVertexSource[] = R"glsl(#version 140
in vec4 position;
in vec4 texcoord;
out vec2 local;
uniform mat4 modelViewProjectionMatrix;
void main()
{
    local = texcoord.zw;
    gl_Position = modelViewProjectionMatrix * position;
}
)glsl";

constexpr const char kFragmentSource[] = R"glsl(#version 140
#include "colormanagement.glsl"
in vec2 local;
out vec4 fragColor;
uniform vec2 halfSize;
uniform float radius;
uniform float thickness;
uniform vec4 shapeColor;
void main()
{
    vec2 q = abs(local) - halfSize + vec2(radius);
    float d = min(max(q.x, q.y), 0.0) + length(max(q, vec2(0.0))) - radius;
    float coverage = clamp(0.5 - d, 0.0, 1.0);
    if (thickness > 0.0) {
        coverage *= clamp(0.5 + d + thickness, 0.0, 1.0);
    }
    float alpha = shapeColor.a * coverage;
    fragColor = nitsToDestinationEncoding(sourceEncodingToNitsInDestinationColorspace(vec4(shapeColor.rgb * alpha, alpha)));
}
)glsl";

struct Vertex
{
    QVector2D position;
    QVector4D attributes;
};

QRectF toDevice(const QRectF &logical, double scale)
{
    return QRectF(logical.topLeft() * scale, logical.size() * scale);
}

KWin::Region scissorFor(const WindowPaint &paint, const QRectF &logical)
{
    const KWin::RenderTarget &renderTarget = paint.renderTarget;
    const QPoint offset = paint.viewport.renderOffset();
    const QSize bufferOffset = renderTarget.transform().map(QSize(offset.x(), offset.y()));
    const KWin::Rect bounds(QPoint(bufferOffset.width(), bufferOffset.height()), renderTarget.size() - 2 * bufferOffset);
    const KWin::Region device(paint.viewport.mapToDeviceCoordinatesAligned(KWin::RectF(logical)));
    return KWin::Region(bounds) & paint.viewport.transform().map(device & renderTarget.transformedRect(), renderTarget.transformedSize());
}

void render(const QRectF &device, const KWin::Region &scissor)
{
    static constexpr std::array<KWin::GLVertexAttrib, 2> layout {
        KWin::GLVertexAttrib {KWin::VA_Position, 2, GL_FLOAT, offsetof(Vertex, position)},
        KWin::GLVertexAttrib {KWin::VA_TexCoord, 4, GL_FLOAT, offsetof(Vertex, attributes)},
    };
    const QPointF centre = device.center();
    const std::array<QPointF, 6> corners {
        device.topLeft(), device.topRight(), device.bottomRight(), device.topLeft(), device.bottomRight(), device.bottomLeft()};
    std::array<Vertex, 6> vertices;
    for (std::size_t index = 0; index < corners.size(); ++index) {
        const QPointF local = corners.at(index) - centre;
        vertices.at(index) = {QVector2D(corners.at(index)), QVector4D(0, 0, local.x(), local.y())};
    }
    KWin::GLVertexBuffer *vbo = KWin::GLVertexBuffer::streamingBuffer();
    vbo->reset();
    vbo->setAttribLayout(std::span<const KWin::GLVertexAttrib>(layout), sizeof(Vertex));
    vbo->setData(vertices.data(), vertices.size() * sizeof(Vertex));
    vbo->setVertexCount(static_cast<int>(vertices.size()));
    vbo->render(scissor, GL_TRIANGLES, true);
}

int windowMask(double opacity)
{
    const unsigned transformed = KWin::Effect::PAINT_WINDOW_TRANSFORMED;
    const unsigned translucent = opacity < 1.0 ? static_cast<unsigned>(KWin::Effect::PAINT_WINDOW_TRANSLUCENT) : 0U;
    return static_cast<int>(transformed | translucent);
}

}

MinimapPainter::MinimapPainter() = default;

MinimapPainter::~MinimapPainter()
{
    release();
}

bool MinimapPainter::load()
{
    if (m_shader) {
        return true;
    }
    if (m_failed) {
        return false;
    }
    m_shader = KWin::ShaderManager::instance()->generateCustomShader({}, kVertexSource, kFragmentSource);
    m_failed = !m_shader;
    if (m_failed) {
        qCWarning(lcKonveyor) << "minimap shape shader failed to build, the minimap is not painted";
    }
    return !m_failed;
}

void MinimapPainter::shape(const WindowPaint &paint, const MinimapShape &shape)
{
    const QRectF visible = shape.rect.intersected(shape.clip);
    const double alpha = shape.color.alphaF() * shape.alpha;
    if (visible.isEmpty() || alpha <= 0.0) {
        return;
    }
    const KWin::Region scissor = scissorFor(paint, visible);
    if (scissor.isEmpty()) {
        return;
    }
    const double scale = paint.viewport.scale();
    const QRectF device = toDevice(shape.rect, scale);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    {
        const KWin::ShaderBinder binder(m_shader.get());
        KWin::GLShader &shader = *m_shader;
        shader.setUniform(KWin::GLShader::Mat4Uniform::ModelViewProjectionMatrix, paint.viewport.projectionMatrix());
        shader.setColorspaceUniforms(
            KWin::ColorDescription::sRGB, paint.renderTarget.colorDescription(), KWin::RenderingIntent::Perceptual);
        shader.setUniform("halfSize", QVector2D(device.width() / 2.0, device.height() / 2.0));
        shader.setUniform("radius", static_cast<float>(std::min({shape.radius * scale, device.width() / 2.0, device.height() / 2.0})));
        shader.setUniform("thickness", static_cast<float>(shape.thickness * scale));
        shader.setUniform(
            "shapeColor", QVector4D(shape.color.redF(), shape.color.greenF(), shape.color.blueF(), static_cast<float>(alpha)));
        render(device, scissor);
    }
    glDisable(GL_BLEND);
}

void MinimapPainter::window(const WindowPaint &paint, KWin::EffectWindow *window, const QRectF &target, const QRectF &clip, double opacity)
{
    const QRectF live = window->frameGeometry();
    const QRectF visible = target.intersected(clip);
    if (live.isEmpty() || visible.isEmpty() || opacity <= 0.0) {
        return;
    }
    const KWin::Region region(paint.viewport.mapToDeviceCoordinatesAligned(KWin::RectF(visible)));
    if (region.isEmpty()) {
        return;
    }
    const double xScale = target.width() / live.width();
    const double yScale = target.height() / live.height();
    const QPointF anchor(target.left() - xScale * live.left(), target.top() - yScale * live.top());
    const QPointF position = window->pos();
    KWin::WindowPaintData data;
    data.setXScale(xScale);
    data.setYScale(yScale);
    data.setXTranslation(anchor.x() + (xScale - 1.0) * position.x());
    data.setYTranslation(anchor.y() + (yScale - 1.0) * position.y());
    data.setOpacity(window->opacity() * opacity);
    if (!KWin::effects->drawWindow(paint.renderTarget, paint.viewport, window, windowMask(data.opacity()), region, data)) {
        qCWarning(lcKonveyor) << "minimap could not draw a window copy of" << window->caption();
    }
}

void MinimapPainter::texture(const WindowPaint &paint, KWin::GLTexture &texture, const QRectF &rect, double opacity)
{
    if (opacity <= 0.0) {
        return;
    }
    const QRectF device = toDevice(rect, paint.viewport.scale());
    QMatrix4x4 matrix = paint.viewport.projectionMatrix();
    matrix.translate(static_cast<float>(device.x()), static_cast<float>(device.y()));
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    {
        KWin::ShaderBinder binder(KWin::ShaderTrait::MapTexture | KWin::ShaderTrait::Modulate | KWin::ShaderTrait::TransformColorspace);
        KWin::GLShader *shader = binder.shader();
        shader->setUniform(KWin::GLShader::Mat4Uniform::ModelViewProjectionMatrix, matrix);
        const auto alpha = static_cast<float>(opacity);
        shader->setUniform(KWin::GLShader::Vec4Uniform::ModulationConstant, QVector4D(alpha, alpha, alpha, alpha));
        shader->setColorspaceUniforms(
            KWin::ColorDescription::sRGB, paint.renderTarget.colorDescription(), KWin::RenderingIntent::Perceptual);
        texture.bind();
        texture.render(device.size());
        texture.unbind();
    }
    glDisable(GL_BLEND);
}

void MinimapPainter::release()
{
    if (!m_shader) {
        m_failed = false;
        return;
    }
    KWin::effects->makeOpenGLContextCurrent();
    m_shader.reset();
    m_failed = false;
}

}
