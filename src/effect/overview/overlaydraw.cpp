#include "overview/overlaydraw.h"

#include <core/rendertarget.h>
#include <core/renderviewport.h>
#include <opengl/glshader.h>
#include <opengl/glvertexbuffer.h>

#include <QVector2D>

#include <algorithm>
#include <array>
#include <cstddef>
#include <span>

namespace Konveyor::Overlay
{

const char kVertexSource[] = R"glsl(#version 140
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

const char kBoxDistance[] = R"glsl(
uniform vec2 halfSize;
uniform vec4 radii;
float boxDistance(vec2 p)
{
    float r = p.x < 0.0 ? (p.y < 0.0 ? radii.x : radii.w) : (p.y < 0.0 ? radii.y : radii.z);
    vec2 q = abs(p) - halfSize + vec2(r);
    return min(max(q.x, q.y), 0.0) + length(max(q, vec2(0.0))) - r;
}
)glsl";

namespace
{

struct Vertex
{
    QVector2D position;
    QVector4D attributes;
};

}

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

KWin::GLVertexBuffer *quad(const QRectF &device, const QRectF &source, const QMatrix4x4 &content)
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
    return vbo;
}

void render(const QRectF &device, const QRectF &source, const QMatrix4x4 &content, const KWin::Region &scissor)
{
    KWin::GLVertexBuffer *vbo = quad(device, source, content);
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

}
