#pragma once

#include "overview/overlaypainter.h"

#include <QMatrix4x4>
#include <QVector4D>

namespace KWin
{
class GLVertexBuffer;
}

namespace Konveyor::Overlay
{

extern const char kVertexSource[];
extern const char kBoxDistance[];

QRectF toDevice(const QRectF &logical, double scale);
KWin::Region scissorFor(const OverlayTarget &target, const QRectF &logical);
KWin::GLVertexBuffer *quad(const QRectF &device, const QRectF &source, const QMatrix4x4 &content);
void render(const QRectF &device, const QRectF &source, const QMatrix4x4 &content, const KWin::Region &scissor);
void setSrgbTarget(KWin::GLShader &shader, const OverlayTarget &target);
void setBox(KWin::GLShader &shader, const QRectF &device, const Config::CornerRadius &radius, double scale);
QVector4D colourOf(const QColor &color, double alpha);

}
