#include "decorations/devicescissor.h"

#include <core/rendertarget.h>
#include <core/renderviewport.h>

namespace Konveyor
{

KWin::Region deviceScissor(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport, const KWin::Region &deviceRegion)
{
    const QPoint offset = viewport.renderOffset();
    const QSize bufferOffset = renderTarget.transform().map(QSize(offset.x(), offset.y()));
    const KWin::Rect bounds(QPoint(bufferOffset.width(), bufferOffset.height()), renderTarget.size() - 2 * bufferOffset);
    return KWin::Region(bounds) & viewport.transform().map(deviceRegion & renderTarget.transformedRect(), renderTarget.transformedSize());
}

}
