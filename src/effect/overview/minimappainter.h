#pragma once

#include "overview/overviewsystem.h"

#include <QColor>
#include <QRectF>

#include <memory>

namespace KWin
{
class EffectWindow;
class GLShader;
class GLTexture;
}

namespace Konveyor
{

struct MinimapShape
{
    QRectF rect;
    double radius = 0;
    double thickness = 0;
    QColor color;
    double alpha = 1;
    QRectF clip;
};

class MinimapPainter final
{
public:
    MinimapPainter();
    ~MinimapPainter();
    MinimapPainter(const MinimapPainter &) = delete;
    MinimapPainter &operator=(const MinimapPainter &) = delete;

    bool load();
    void shape(const WindowPaint &paint, const MinimapShape &shape);
    void window(const WindowPaint &paint, KWin::EffectWindow *window, const QRectF &target, const QRectF &clip, double opacity);
    void texture(const WindowPaint &paint, KWin::GLTexture &texture, const QRectF &rect, double opacity);
    void release();

private:
    std::unique_ptr<KWin::GLShader> m_shader;
    bool m_failed = false;
};

}
