#include "overview/overlaypainter.h"

#include "config/log.h"
#include "decorations/accentcolor.h"
#include "decorations/styledborders.h"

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

#include <QMatrix4x4>
#include <QVector2D>
#include <QVector4D>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>

namespace Konveyor
{

namespace
{

constexpr const char kVertexSource[] = R"glsl(#version 140
in vec4 position;
in vec4 texcoord;
out vec2 uv;
out vec2 local;
uniform mat4 modelViewProjectionMatrix;
void main()
{
    uv = texcoord.xy;
    local = texcoord.zw;
    gl_Position = modelViewProjectionMatrix * position;
}
)glsl";

constexpr const char kBoxDistance[] = R"glsl(
uniform vec2 halfSize;
uniform vec4 radii;
float boxDistance(vec2 p)
{
    float r = p.x < 0.0 ? (p.y < 0.0 ? radii.x : radii.w) : (p.y < 0.0 ? radii.y : radii.z);
    vec2 q = abs(p) - halfSize + vec2(r);
    return min(max(q.x, q.y), 0.0) + length(max(q, vec2(0.0))) - r;
}
)glsl";

constexpr const char kShapeHead[] = R"glsl(#version 140
#include "colormanagement.glsl"
in vec2 uv;
in vec2 local;
out vec4 fragColor;
uniform vec4 shapeColor;
uniform float thickness;
uniform float feather;
uniform int segment;
uniform vec2 segmentFrom;
uniform vec2 segmentTo;
)glsl";

constexpr const char kShapeMain[] = R"glsl(
float segmentDistance(vec2 p)
{
    vec2 along = segmentTo - segmentFrom;
    float h = clamp(dot(p - segmentFrom, along) / dot(along, along), 0.0, 1.0);
    return length(p - segmentFrom - h * along) - 0.5 * thickness;
}
void main()
{
    float d = segment == 1 ? segmentDistance(local) : boxDistance(local);
    float coverage = clamp(0.5 - d / feather, 0.0, 1.0);
    if (segment == 0 && thickness > 0.0) {
        coverage *= clamp(0.5 + (d + thickness) / feather, 0.0, 1.0);
    }
    float alpha = shapeColor.a * coverage;
    fragColor = nitsToDestinationEncoding(sourceEncodingToNitsInDestinationColorspace(vec4(shapeColor.rgb * alpha, alpha)));
}
)glsl";

constexpr const char kTextureHead[] = R"glsl(#version 140
in vec2 uv;
in vec2 local;
out vec4 fragColor;
uniform sampler2D sampler;
uniform float brightness;
uniform float opacity;
)glsl";

constexpr const char kTextureMain[] = R"glsl(
void main()
{
    vec4 colour = texture(sampler, uv);
    float coverage = clamp(0.5 - boxDistance(local), 0.0, 1.0) * opacity;
    fragColor = vec4(colour.rgb * brightness, colour.a) * coverage;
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

KWin::Region scissorFor(const OverlayTarget &target, const QRectF &logical)
{
    const KWin::RenderTarget &renderTarget = target.renderTarget;
    const QPoint offset = target.viewport.renderOffset();
    const QSize bufferOffset = renderTarget.transform().map(QSize(offset.x(), offset.y()));
    const KWin::Rect bounds(QPoint(bufferOffset.width(), bufferOffset.height()), renderTarget.size() - 2 * bufferOffset);
    const KWin::Region device = KWin::Region(target.viewport.mapToDeviceCoordinatesAligned(KWin::RectF(logical))) & target.deviceRegion;
    return KWin::Region(bounds) & target.viewport.transform().map(device & renderTarget.transformedRect(), renderTarget.transformedSize());
}

void render(const QRectF &device, const QRectF &source, const QMatrix4x4 &content, const KWin::Region &scissor)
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
        const QPointF corner = corners.at(index);
        const double fx = (corner.x() - device.left()) / device.width();
        const double fy = (corner.y() - device.top()) / device.height();
        const QPointF uv = content.map(QPointF(source.left() + fx * source.width(), source.top() + fy * source.height()));
        const QPointF local = corner - centre;
        vertices.at(index) = {QVector2D(corner), QVector4D(uv.x(), uv.y(), local.x(), local.y())};
    }
    KWin::GLVertexBuffer *vbo = KWin::GLVertexBuffer::streamingBuffer();
    vbo->reset();
    vbo->setAttribLayout(std::span<const KWin::GLVertexAttrib>(layout), sizeof(Vertex));
    vbo->setData(vertices.data(), vertices.size() * sizeof(Vertex));
    vbo->setVertexCount(static_cast<int>(vertices.size()));
    glEnable(GL_SCISSOR_TEST);
    vbo->render(scissor, GL_TRIANGLES, true);
    glDisable(GL_SCISSOR_TEST);
}

void setBox(KWin::GLShader &shader, const QRectF &device, const Config::CornerRadius &radius, double scale)
{
    const double limit = std::min(device.width(), device.height()) / 2.0;
    const auto corner = [limit, scale](double r) { return static_cast<float>(std::clamp(r * scale, 0.0, limit)); };
    shader.setUniform("halfSize", QVector2D(device.width() / 2.0, device.height() / 2.0));
    shader.setUniform(
        "radii", QVector4D(corner(radius.topLeft), corner(radius.topRight), corner(radius.bottomRight), corner(radius.bottomLeft)));
}

QVector4D colourOf(const QColor &color, double alpha)
{
    return QVector4D(color.redF(), color.greenF(), color.blueF(), static_cast<float>(color.alphaF() * alpha));
}

QColor paintColour(const AccentColor &accent, const Config::Paint &paint)
{
    if (paint.gradient) {
        return paint.gradient->from;
    }
    return resolvedColors(accent, {paint}).constFirst();
}

int windowMask(double opacity)
{
    const unsigned transformed = KWin::Effect::PAINT_WINDOW_TRANSFORMED;
    const unsigned translucent = opacity < 1.0 ? static_cast<unsigned>(KWin::Effect::PAINT_WINDOW_TRANSLUCENT) : 0U;
    return static_cast<int>(transformed | translucent);
}

}

RingLook ringLookFrom(const Config::Config &config, const AccentColor &accent)
{
    const Config::Border &ring = config.layout.focusRing;
    if (!ring.activeStyle.isEmpty()) {
        for (const Config::BorderStyle &style : config.borderStyles) {
            if (style.name == ring.activeStyle && !style.layers.isEmpty()) {
                return {resolvedColors(accent, style.layers.constFirst().colors).constFirst(), ring.width};
            }
        }
    }
    if (ring.active.isSet()) {
        return {paintColour(accent, ring.active), ring.width};
    }
    return {accent.colorFor(Config::ColorSource::SystemAccent), ring.width};
}

OverlayPainter::OverlayPainter()
    : m_deleted(connect(KWin::effects, &KWin::EffectsHandler::windowDeleted, this, &OverlayPainter::forget))
{ }

OverlayPainter::~OverlayPainter()
{
    disconnect(m_deleted);
    release();
}

bool OverlayPainter::load()
{
    if (m_shapeShader && m_textureShader) {
        return true;
    }
    if (m_failed) {
        return false;
    }
    KWin::ShaderManager *manager = KWin::ShaderManager::instance();
    m_shapeShader = manager->generateCustomShader({}, kVertexSource, QByteArray(kShapeHead) + kBoxDistance + kShapeMain);
    m_textureShader = manager->generateCustomShader({}, kVertexSource, QByteArray(kTextureHead) + kBoxDistance + kTextureMain);
    m_failed = !m_shapeShader || !m_textureShader;
    if (m_failed) {
        qCWarning(lcKonveyor) << "overview overlay shaders failed to build, the overview paints no overlay";
        m_shapeShader.reset();
        m_textureShader.reset();
    }
    return !m_failed;
}

void OverlayPainter::shape(const OverlayTarget &target, const OverlayShape &shape)
{
    const double alpha = shape.color.alphaF() * shape.alpha;
    if (alpha <= 0.0 || shape.rect.isEmpty() || !load()) {
        return;
    }
    const double reach = shape.thickness > 0.0 ? 0.0 : shape.feather / 2.0;
    const QRectF bounds = shape.rect.adjusted(-reach, -reach, reach, reach);
    const KWin::Region scissor = scissorFor(target, bounds.intersected(shape.clip));
    if (scissor.isEmpty()) {
        return;
    }
    const double scale = target.viewport.scale();
    const QRectF device = toDevice(bounds, scale);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    {
        const KWin::ShaderBinder binder(m_shapeShader.get());
        KWin::GLShader &shader = *m_shapeShader;
        shader.setUniform(KWin::GLShader::Mat4Uniform::ModelViewProjectionMatrix, target.viewport.projectionMatrix());
        shader.setColorspaceUniforms(
            KWin::ColorDescription::sRGB, target.renderTarget.colorDescription(), KWin::RenderingIntent::Perceptual);
        setBox(shader, toDevice(shape.rect, scale), shape.radius, scale);
        shader.setUniform("segment", 0);
        shader.setUniform("thickness", static_cast<float>(shape.thickness * scale));
        shader.setUniform("feather", static_cast<float>(std::max(shape.feather * scale, 1.0)));
        shader.setUniform("shapeColor", colourOf(shape.color, shape.alpha));
        render(device, QRectF(0, 0, 1, 1), QMatrix4x4(), scissor);
    }
    glDisable(GL_BLEND);
}

void OverlayPainter::chevron(const OverlayTarget &target, const OverlayChevron &chevron)
{
    const double length = std::hypot(chevron.direction.x(), chevron.direction.y());
    if (chevron.color.alphaF() * chevron.alpha <= 0.0 || chevron.span <= 0.0 || length <= 0.0 || !load()) {
        return;
    }
    const QPointF forward = chevron.direction / length;
    const QPointF across(-forward.y(), forward.x());
    const double half = chevron.span / 2.0;
    const QPointF back = chevron.tip - half * forward;
    const std::array<QPointF, 2> ends {back + half * across, back - half * across};
    const double scale = target.viewport.scale();
    const double reach = chevron.thickness;
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    {
        const KWin::ShaderBinder binder(m_shapeShader.get());
        KWin::GLShader &shader = *m_shapeShader;
        shader.setUniform(KWin::GLShader::Mat4Uniform::ModelViewProjectionMatrix, target.viewport.projectionMatrix());
        shader.setColorspaceUniforms(
            KWin::ColorDescription::sRGB, target.renderTarget.colorDescription(), KWin::RenderingIntent::Perceptual);
        shader.setUniform("segment", 1);
        shader.setUniform("thickness", static_cast<float>(chevron.thickness * scale));
        shader.setUniform("feather", static_cast<float>(scale));
        shader.setUniform("shapeColor", colourOf(chevron.color, chevron.alpha));
        for (const QPointF &end : ends) {
            const QRectF bounds = QRectF(chevron.tip, end).normalized().adjusted(-reach, -reach, reach, reach);
            const KWin::Region scissor = scissorFor(target, bounds);
            if (scissor.isEmpty()) {
                continue;
            }
            const QRectF device = toDevice(bounds, scale);
            shader.setUniform("segmentFrom", QVector2D(chevron.tip * scale - device.center()));
            shader.setUniform("segmentTo", QVector2D(end * scale - device.center()));
            render(device, QRectF(0, 0, 1, 1), QMatrix4x4(), scissor);
        }
    }
    glDisable(GL_BLEND);
}

void OverlayPainter::texture(const OverlayTarget &target, KWin::GLTexture &texture, const OverlayTexture &look)
{
    if (look.opacity <= 0.0 || look.rect.isEmpty() || look.source.isEmpty() || !load()) {
        return;
    }
    const KWin::Region scissor = scissorFor(target, look.rect);
    if (scissor.isEmpty()) {
        return;
    }
    const double scale = target.viewport.scale();
    const QRectF device = toDevice(look.rect, scale);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    {
        const KWin::ShaderBinder binder(m_textureShader.get());
        KWin::GLShader &shader = *m_textureShader;
        shader.setUniform(KWin::GLShader::Mat4Uniform::ModelViewProjectionMatrix, target.viewport.projectionMatrix());
        shader.setUniform(KWin::GLShader::IntUniform::Sampler, 0);
        setBox(shader, device, look.radius, scale);
        shader.setUniform("brightness", static_cast<float>(look.brightness));
        shader.setUniform("opacity", static_cast<float>(look.opacity));
        texture.bind();
        render(device, look.source, texture.matrix(KWin::NormalizedCoordinates), scissor);
        texture.unbind();
    }
    glDisable(GL_BLEND);
}

void OverlayPainter::window(const OverlayTarget &target, KWin::EffectWindow *window, const QRectF &rect, const QRectF &clip, double opacity)
{
    const QRectF live = window->frameGeometry();
    const QRectF visible = rect.intersected(clip);
    if (live.isEmpty() || visible.isEmpty() || opacity <= 0.0) {
        return;
    }
    const KWin::Region region = KWin::Region(target.viewport.mapToDeviceCoordinatesAligned(KWin::RectF(visible))) & target.deviceRegion;
    if (region.isEmpty()) {
        return;
    }
    const double xScale = rect.width() / live.width();
    const double yScale = rect.height() / live.height();
    const QPointF anchor(rect.left() - xScale * live.left(), rect.top() - yScale * live.top());
    const QPointF position = window->pos();
    KWin::WindowPaintData data;
    data.setXScale(xScale);
    data.setYScale(yScale);
    data.setXTranslation(anchor.x() + (xScale - 1.0) * position.x());
    data.setYTranslation(anchor.y() + (yScale - 1.0) * position.y());
    data.setOpacity(window->opacity() * opacity);
    if (!KWin::effects->drawWindow(target.renderTarget, target.viewport, window, windowMask(data.opacity()), region, data)) {
        qCWarning(lcKonveyor) << "overview overlay could not draw a window copy of" << window->caption();
    }
}

void OverlayPainter::release()
{
    if (m_wallpapers.empty() && !m_shapeShader && !m_textureShader) {
        m_failed = false;
        return;
    }
    KWin::effects->makeOpenGLContextCurrent();
    for (auto &[window, wallpaper] : m_wallpapers) {
        disconnect(wallpaper.damage);
    }
    m_wallpapers.clear();
    m_shapeShader.reset();
    m_textureShader.reset();
    m_failed = false;
}

}
