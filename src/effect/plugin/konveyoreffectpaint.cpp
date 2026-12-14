#include "plugin/konveyoreffect_p.h"

#include <core/output.h>
#include <core/renderviewport.h>
#include <effect/effectwindow.h>

#include <QScopeGuard>

namespace Konveyor
{

void KonveyorEffect::prePaintWindow(KWin::RenderView *view, KWin::EffectWindow *w, KWin::WindowPrePaintData &data)
{
    CpuSpan cpu(*d->overview);
    if (spillHome(w->window()) || isDragged(w->window()) || d->cornerCut.contains(w)) {
        data.setTranslucent();
    }
    d->overview->prePaintWindow(view, w, data);
    cpu.end();
    KWin::Effect::prePaintWindow(view, w, data);
}

PaintWindowResult KonveyorEffect::paintWindow(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport,
    KWin::EffectWindow *w, int mask, const KWin::Region &deviceRegion, KWin::WindowPaintData &data)
{
    const auto overlay = qScopeGuard([&] { d->overview->windowPainted(w, renderTarget, viewport); });
    CpuSpan cpu(*d->overview);
    const std::optional<QRectF> home = spillHome(w->window());
    const KWin::Region clipped = home ? deviceRegion & viewport.mapToDeviceCoordinatesAligned(KWin::RectF(*home)) : deviceRegion;
    if (clipped.isEmpty()) {
        return PaintWindowResult(true);
    }
    WindowPaint paint {renderTarget, viewport, w, mask, clipped, data};
    if (!d->overview->placeWindow(paint)) {
        return PaintWindowResult(true);
    }
    cpu.end();
    const auto paintOver = qScopeGuard([&] {
        CpuSpan over(*d->overview);
        if (d->decorations.paintsBorders()) {
            if (const std::optional<Layout::WindowId> id = d->windows.idOf(w->window())) {
                d->decorations.paintBorders(*id, {renderTarget, viewport, paint.deviceRegion, w, data});
            }
        }
    });
    return KWin::Effect::paintWindow(renderTarget, viewport, w, paint.mask, paint.deviceRegion, data);
}

void KonveyorEffect::prePaintScreen(KWin::ScreenPrePaintData &data)
{
    CpuSpan cpu(*d->overview);
    d->overview->prePaintScreen(data);
    cpu.end();
    KWin::Effect::prePaintScreen(data);
}

KWinPaint::ScreenResult KonveyorEffect::paintScreen(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport, int mask,
    const KWin::Region &deviceRegion, KWin::LogicalOutput *screen)
{
    d->overview->beginScreen(deviceRegion);
    if (!KWinPaint::completed([&] { return KWin::Effect::paintScreen(renderTarget, viewport, mask, deviceRegion, screen); })) {
        return KWinPaint::ScreenResult(false);
    }
    CpuSpan cpu(*d->overview);
    d->overview->endScreen(renderTarget, viewport);
    return KWinPaint::ScreenResult(true);
}

void KonveyorEffect::postPaintScreen()
{
    d->decorations.scheduleBorderFrames();
    d->overview->postPaintScreen();
    KWin::Effect::postPaintScreen();
}

}
