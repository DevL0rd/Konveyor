#include "overview/overviewpainter.h"

#include "config/log.h"

#include <core/colorspace.h>
#include <core/output.h>
#include <core/rendertarget.h>
#include <core/renderviewport.h>
#include <effect/effecthandler.h>
#include <effect/effectwindow.h>
#include <opengl/glframebuffer.h>
#include <opengl/glshader.h>
#include <opengl/glshadermanager.h>
#include <opengl/gltexture.h>
#include <opengl/glvertexbuffer.h>

#include <QVector2D>
#include <QVector4D>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>
#include <vector>

namespace Konveyor
{

namespace
{

constexpr double kOutlineWidth = 2.0;
constexpr double kPlusArm = 0.08;
constexpr double kPlusThickness = 0.012;
constexpr double kInactiveOutlineAlpha = 0.2;
constexpr double kPlusAlpha = 0.45;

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

constexpr const char kRoundedDistance[] = R"glsl(
uniform vec2 halfSize;
uniform float radius;
float roundedDistance(vec2 p)
{
    vec2 q = abs(p) - halfSize + vec2(radius);
    return min(max(q.x, q.y), 0.0) + length(max(q, vec2(0.0))) - radius;
}
)glsl";

constexpr const char kTexturedHead[] = R"glsl(#version 140
in vec2 uv;
in vec2 local;
out vec4 fragColor;
uniform sampler2D sampler;
)glsl";

constexpr const char kTexturedMain[] = R"glsl(
void main()
{
    fragColor = texture(sampler, uv) * clamp(0.5 - roundedDistance(local), 0.0, 1.0);
}
)glsl";

constexpr const char kShapeHead[] = R"glsl(#version 140
#include "colormanagement.glsl"
in vec2 uv;
in vec2 local;
out vec4 fragColor;
uniform vec4 shapeColor;
uniform float thickness;
)glsl";

constexpr const char kShapeMain[] = R"glsl(
void main()
{
    float d = roundedDistance(local);
    float coverage = clamp(0.5 - d, 0.0, 1.0);
    if (thickness > 0.0) {
        coverage *= clamp(0.5 + d + thickness, 0.0, 1.0);
    }
    float alpha = shapeColor.a * coverage;
    fragColor = nitsToDestinationEncoding(sourceEncodingToNitsInDestinationColorspace(vec4(shapeColor.rgb * alpha, alpha)));
}
)glsl";

QByteArray fragment(const char *head, const char *main)
{
    return QByteArray(head) + kRoundedDistance + main;
}

struct Vertex
{
    QVector2D position;
    QVector4D attributes;
};

QRectF toDevice(const QRectF &logical, double scale)
{
    return QRectF(logical.topLeft() * scale, logical.size() * scale);
}

std::vector<Vertex> quad(const QRectF &device)
{
    const QPointF centre = device.center();
    const std::array<QPointF, 6> corners {
        device.topLeft(), device.topRight(), device.bottomRight(), device.topLeft(), device.bottomRight(), device.bottomLeft()};
    std::vector<Vertex> vertices;
    vertices.reserve(corners.size());
    for (const QPointF &corner : corners) {
        const double u = (corner.x() - device.left()) / device.width();
        const double v = 1.0 - (corner.y() - device.top()) / device.height();
        const QPointF local = corner - centre;
        vertices.push_back({QVector2D(corner), QVector4D(u, v, local.x(), local.y())});
    }
    return vertices;
}

KWin::Region scissorRegion(const WindowPaint &paint)
{
    const KWin::RenderTarget &renderTarget = paint.renderTarget;
    const QPoint offset = paint.viewport.renderOffset();
    const QSize bufferOffset = renderTarget.transform().map(QSize(offset.x(), offset.y()));
    const KWin::Rect bounds(QPoint(bufferOffset.width(), bufferOffset.height()), renderTarget.size() - 2 * bufferOffset);
    return KWin::Region(bounds)
        & paint.viewport.transform().map(paint.deviceRegion & renderTarget.transformedRect(), renderTarget.transformedSize());
}

void render(const std::vector<Vertex> &vertices, const KWin::Region &scissor)
{
    static constexpr std::array<KWin::GLVertexAttrib, 2> layout {
        KWin::GLVertexAttrib {KWin::VA_Position, 2, GL_FLOAT, offsetof(Vertex, position)},
        KWin::GLVertexAttrib {KWin::VA_TexCoord, 4, GL_FLOAT, offsetof(Vertex, attributes)},
    };
    KWin::GLVertexBuffer *vbo = KWin::GLVertexBuffer::streamingBuffer();
    vbo->reset();
    vbo->setAttribLayout(std::span<const KWin::GLVertexAttrib>(layout), sizeof(Vertex));
    vbo->setData(vertices.data(), vertices.size() * sizeof(Vertex));
    vbo->setVertexCount(static_cast<int>(vertices.size()));
    vbo->render(scissor, GL_TRIANGLES, true);
}

struct Shape
{
    QRectF device;
    double radius = 0;
    double thickness = 0;
    QColor color;
    double alpha = 1;
};

void drawShape(KWin::GLShader &shader, const KWin::Region &scissor, const Shape &shape)
{
    shader.setUniform("halfSize", QVector2D(shape.device.width() / 2.0, shape.device.height() / 2.0));
    shader.setUniform("radius", static_cast<float>(std::min({shape.radius, shape.device.width() / 2.0, shape.device.height() / 2.0})));
    shader.setUniform("thickness", static_cast<float>(shape.thickness));
    shader.setUniform("shapeColor",
        QVector4D(shape.color.redF(), shape.color.greenF(), shape.color.blueF(), static_cast<float>(shape.color.alphaF() * shape.alpha)));
    render(quad(shape.device), scissor);
}

}

OverviewPainter::OverviewPainter()
{
    connect(KWin::effects, &KWin::EffectsHandler::windowDeleted, this, &OverviewPainter::forget);
}

OverviewPainter::~OverviewPainter()
{
    release();
}

bool OverviewPainter::load()
{
    if (m_texturedShader && m_shapeShader) {
        return true;
    }
    if (m_failed) {
        return false;
    }
    KWin::ShaderManager *manager = KWin::ShaderManager::instance();
    m_texturedShader = manager->generateCustomShader({}, kVertexSource, fragment(kTexturedHead, kTexturedMain));
    m_shapeShader = manager->generateCustomShader({}, kVertexSource, fragment(kShapeHead, kShapeMain));
    m_failed = !m_texturedShader || !m_shapeShader;
    if (m_failed) {
        qCWarning(lcKonveyor) << "overview card shaders failed to build, the overview paints no cards";
    }
    return !m_failed;
}

bool OverviewPainter::paintBackdrop(WindowPaint &paint, const Layout::StackResult &stack, const BackdropLook &look)
{
    paint.data.multiplyBrightness(1.0 - look.t * look.dim);
    if (!KWin::effects->paintWindow(paint.renderTarget, paint.viewport, paint.window, paint.mask, paint.deviceRegion, paint.data)) {
        qCWarning(lcKonveyor) << "overview backdrop paint failed on" << stack.output;
        return false;
    }
    if (!load()) {
        return false;
    }
    const Wallpaper *wallpaper = wallpaperFor(paint);
    if (!wallpaper) {
        return false;
    }
    const QRectF renderRect = paint.viewport.renderRect();
    for (const Layout::PlacedCard &card : stack.cards) {
        if (card.visible && card.rect.intersects(renderRect)) {
            drawCard(paint, card, *wallpaper, look);
        }
    }
    return true;
}

OverviewPainter::Wallpaper *OverviewPainter::wallpaperFor(const WindowPaint &paint)
{
    KWin::EffectWindow *desktop = paint.window;
    const QRectF geometry = desktop->frameGeometry();
    const double scale = paint.viewport.scale();
    const QSize size(std::lround(geometry.width() * scale), std::lround(geometry.height() * scale));
    if (size.isEmpty()) {
        qCWarning(lcKonveyor) << "overview backdrop window has an empty frame, no cards painted";
        return nullptr;
    }
    auto [found, added] = m_wallpapers.try_emplace(desktop);
    Wallpaper &wallpaper = found->second;
    if (added) {
        wallpaper.damage = connect(desktop, &KWin::EffectWindow::windowDamaged, this, [this, desktop] {
            const auto damaged = m_wallpapers.find(desktop);
            if (damaged != m_wallpapers.end()) {
                damaged->second.dirty = true;
            }
        });
    }
    if (!wallpaper.texture || wallpaper.texture->size() != size) {
        wallpaper.framebuffer.reset();
        wallpaper.texture = KWin::GLTexture::allocate(GL_RGBA8, size);
        if (!wallpaper.texture) {
            qCWarning(lcKonveyor) << "overview could not allocate a card wallpaper texture of" << size;
            return nullptr;
        }
        wallpaper.texture->setFilter(GL_LINEAR);
        wallpaper.texture->setWrapMode(GL_CLAMP_TO_EDGE);
        wallpaper.framebuffer = std::make_unique<KWin::GLFramebuffer>(wallpaper.texture.get());
        if (!wallpaper.framebuffer->valid()) {
            qCWarning(lcKonveyor) << "overview could not create a card wallpaper framebuffer of" << size;
            wallpaper.framebuffer.reset();
            wallpaper.texture.reset();
            return nullptr;
        }
        wallpaper.dirty = true;
    }
    if (wallpaper.dirty) {
        KWin::RenderTarget target(wallpaper.framebuffer.get(), paint.renderTarget.colorDescription());
        const KWin::RenderViewport viewport(KWin::RectF(geometry), scale, target, QPoint());
        KWin::GLFramebuffer::pushFramebuffer(wallpaper.framebuffer.get());
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT);
        KWin::WindowPaintData data;
        const bool drawn
            = KWin::effects->drawWindow(target, viewport, desktop, KWin::Effect::PAINT_WINDOW_TRANSFORMED, KWin::Region::infinite(), data);
        KWin::GLFramebuffer::popFramebuffer();
        if (!drawn) {
            qCWarning(lcKonveyor) << "overview could not draw the card wallpaper";
            return nullptr;
        }
        wallpaper.dirty = false;
    }
    return &wallpaper;
}

void OverviewPainter::drawCard(
    const WindowPaint &paint, const Layout::PlacedCard &card, const Wallpaper &wallpaper, const BackdropLook &look)
{
    const double scale = paint.viewport.scale();
    const QRectF device = toDevice(card.rect, scale);
    const double radius = card.radius * scale;
    const KWin::Region scissor = scissorRegion(paint);
    if (scissor.isEmpty()) {
        return;
    }
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    {
        const KWin::ShaderBinder binder(m_texturedShader.get());
        KWin::GLShader &shader = *m_texturedShader;
        shader.setUniform(KWin::GLShader::Mat4Uniform::ModelViewProjectionMatrix, paint.viewport.projectionMatrix());
        shader.setUniform(KWin::GLShader::IntUniform::Sampler, 0);
        shader.setUniform("halfSize", QVector2D(device.width() / 2.0, device.height() / 2.0));
        shader.setUniform("radius", static_cast<float>(std::min({radius, device.width() / 2.0, device.height() / 2.0})));
        wallpaper.texture->bind();
        render(quad(device), scissor);
        wallpaper.texture->unbind();
    }
    {
        const KWin::ShaderBinder binder(m_shapeShader.get());
        KWin::GLShader &shader = *m_shapeShader;
        shader.setUniform(KWin::GLShader::Mat4Uniform::ModelViewProjectionMatrix, paint.viewport.projectionMatrix());
        shader.setColorspaceUniforms(
            KWin::ColorDescription::sRGB, paint.renderTarget.colorDescription(), KWin::RenderingIntent::Perceptual);
        if (card.isEmpty) {
            const double side = std::min(device.width(), device.height());
            const double arm = side * kPlusArm;
            const double thickness = std::max(side * kPlusThickness, scale);
            const QPointF centre = device.center();
            const QColor white(Qt::white);
            drawShape(shader, scissor,
                {QRectF(centre.x() - arm, centre.y() - thickness / 2.0, 2.0 * arm, thickness), thickness / 2.0, 0, white,
                    kPlusAlpha * look.t});
            drawShape(shader, scissor,
                {QRectF(centre.x() - thickness / 2.0, centre.y() - arm, thickness, 2.0 * arm), thickness / 2.0, 0, white,
                    kPlusAlpha * look.t});
        }
        const QColor outline = card.isActive ? look.accent : QColor(Qt::white);
        const double alpha = (card.isActive ? 1.0 : kInactiveOutlineAlpha) * card.outline;
        if (alpha > 0) {
            drawShape(shader, scissor, {device, radius, kOutlineWidth * scale, outline, alpha});
        }
    }
    glDisable(GL_BLEND);
}

void OverviewPainter::release()
{
    if (m_wallpapers.empty() && !m_texturedShader && !m_shapeShader) {
        return;
    }
    KWin::effects->makeOpenGLContextCurrent();
    for (auto &[window, wallpaper] : m_wallpapers) {
        disconnect(wallpaper.damage);
    }
    m_wallpapers.clear();
    m_texturedShader.reset();
    m_shapeShader.reset();
    m_failed = false;
}

void OverviewPainter::forget(KWin::EffectWindow *window)
{
    const auto found = m_wallpapers.find(window);
    if (found == m_wallpapers.end()) {
        return;
    }
    disconnect(found->second.damage);
    KWin::effects->makeOpenGLContextCurrent();
    m_wallpapers.erase(found);
}

}
