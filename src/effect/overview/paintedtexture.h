#pragma once

#include <QSize>

#include <functional>
#include <memory>

class QPainter;

namespace KWin
{
class GLTexture;
}

namespace Konveyor
{

std::unique_ptr<KWin::GLTexture> uploadPainted(const QSize &pixels, double scale, const std::function<void(QPainter &)> &paint);

}
