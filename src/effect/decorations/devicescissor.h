#pragma once

#include <core/region.h>

namespace KWin
{
class RenderTarget;
class RenderViewport;
}

namespace Konveyor
{

KWin::Region deviceScissor(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport, const KWin::Region &deviceRegion);

}
