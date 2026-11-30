#include "overview/overlaypainter.h"
#include "overview/overlaydraw.h"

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

#include <algorithm>
#include <array>
#include <cmath>

namespace Konveyor
{

namespace
{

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
    m_shapeShader = manager->generateCustomShader({}, Overlay::kVertexSource, QByteArray(kShapeHead) + Overlay::kBoxDistance + kShapeMain);
    m_textureShader
        = manager->generateCustomShader({}, Overlay::kVertexSource, QByteArray(kTextureHead) + Overlay::kBoxDistance + kTextureMain);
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
    const KWin::Region scissor = Overlay::scissorFor(target, bounds.intersected(shape.clip));
    if (scissor.isEmpty()) {
        return;
    }
    const double scale = target.viewport.scale();
    const QRectF device = Overlay::toDevice(bounds, scale);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    {
        const KWin::ShaderBinder binder(m_shapeShader.get());
        KWin::GLShader &shader = *m_shapeShader;
        shader.setUniform(KWin::GLShader::Mat4Uniform::ModelViewProjectionMatrix, target.viewport.projectionMatrix());
        shader.setColorspaceUniforms(
            KWin::ColorDescription::sRGB, target.renderTarget.colorDescription(), KWin::RenderingIntent::Perceptual);
        Overlay::setBox(shader, Overlay::toDevice(shape.rect, scale), shape.radius, scale);
        shader.setUniform("segment", 0);
        shader.setUniform("thickness", static_cast<float>(shape.thickness * scale));
        shader.setUniform("feather", static_cast<float>(std::max(shape.feather * scale, 1.0)));
        shader.setUniform("shapeColor", Overlay::colourOf(shape.color, shape.alpha));
        Overlay::render(device, QRectF(0, 0, 1, 1), QMatrix4x4(), scissor);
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
        shader.setUniform("shapeColor", Overlay::colourOf(chevron.color, chevron.alpha));
        for (const QPointF &end : ends) {
            const QRectF bounds = QRectF(chevron.tip, end).normalized().adjusted(-reach, -reach, reach, reach);
            const KWin::Region scissor = Overlay::scissorFor(target, bounds);
            if (scissor.isEmpty()) {
                continue;
            }
            const QRectF device = Overlay::toDevice(bounds, scale);
            shader.setUniform("segmentFrom", QVector2D(chevron.tip * scale - device.center()));
            shader.setUniform("segmentTo", QVector2D(end * scale - device.center()));
            Overlay::render(device, QRectF(0, 0, 1, 1), QMatrix4x4(), scissor);
        }
    }
    glDisable(GL_BLEND);
}

void OverlayPainter::texture(const OverlayTarget &target, KWin::GLTexture &texture, const OverlayTexture &look)
{
    if (look.opacity <= 0.0 || look.rect.isEmpty() || look.source.isEmpty() || !load()) {
        return;
    }
    const KWin::Region scissor = Overlay::scissorFor(target, look.rect);
    if (scissor.isEmpty()) {
        return;
    }
    const double scale = target.viewport.scale();
    const QRectF device = Overlay::toDevice(look.rect, scale);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    {
        const KWin::ShaderBinder binder(m_textureShader.get());
        KWin::GLShader &shader = *m_textureShader;
        shader.setUniform(KWin::GLShader::Mat4Uniform::ModelViewProjectionMatrix, target.viewport.projectionMatrix());
        shader.setUniform(KWin::GLShader::IntUniform::Sampler, 0);
        Overlay::setBox(shader, device, look.radius, scale);
        shader.setUniform("brightness", static_cast<float>(look.brightness));
        shader.setUniform("opacity", static_cast<float>(look.opacity));
        texture.bind();
        Overlay::render(device, look.source, texture.matrix(KWin::NormalizedCoordinates), scissor);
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
    if (m_wallpapers.empty() && !m_shapeShader && !m_textureShader && !m_effects.loaded()) {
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
    m_effects.release();
    m_failed = false;
}

}
