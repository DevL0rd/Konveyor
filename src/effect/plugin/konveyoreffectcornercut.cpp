#include "plugin/konveyoreffect_p.h"

#include "config/log.h"

#include <effect/effectwindow.h>

namespace Konveyor
{

void KonveyorEffect::connectCornerCuts()
{
    connect(KWin::effects, &KWin::EffectsHandler::windowDeleted, this, [this](KWin::EffectWindow *window) { d->cornerCut.forget(window); });
    const auto watch
        = [this](KWin::Window *window) { connect(window, &KWin::Window::decorationChanged, this, &KonveyorEffect::scheduleFlush); };
    connect(KWin::workspace(), &KWin::Workspace::windowAdded, this, watch);
    for (KWin::Window *window : KWin::workspace()->windows()) {
        watch(window);
    }
}

void KonveyorEffect::updateCornerCuts(const QList<Layout::WindowState> &states)
{
    QHash<KWin::EffectWindow *, KWin::BorderRadius> cuts;
    for (const Layout::WindowState &state : states) {
        KWin::Window *window = d->windows.windowOf(state.id);
        if (!window || !window->effectWindow()) {
            continue;
        }
        if (const std::optional<KWin::BorderRadius> cut = CornerCut::wanted(window, state)) {
            cuts.insert(window->effectWindow(), *cut);
        }
    }
    const bool blocked = !cuts.isEmpty() && !KWin::effects->isOpenGLCompositing();
    if (blocked && !d->cornerCutBlocked) {
        qCWarning(lcKonveyor) << "clip-to-geometry cannot cut decorated windows without OpenGL compositing";
    }
    d->cornerCutBlocked = blocked;
    if (blocked) {
        cuts.clear();
    }
    const CornerCut::Retarget retarget = d->cornerCut.retarget(cuts);
    for (KWin::EffectWindow *window : retarget.dropped) {
        unredirect(window);
        window->addRepaintFull();
    }
    for (KWin::EffectWindow *window : retarget.changed) {
        redirect(window);
        window->addRepaintFull();
    }
}

bool KonveyorEffect::drawWindow(const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport, KWin::EffectWindow *w,
    int mask, const KWin::Region &deviceRegion, KWin::WindowPaintData &data)
{
    KWin::GLShader *shader = d->cornerCut.prepare(w, viewport);
    if (!shader) {
        return KWin::OffscreenEffect::drawWindow(renderTarget, viewport, w, mask, deviceRegion, data);
    }
    setShader(w, shader);
    const CornerCut::Paint paint {renderTarget, viewport, mask, deviceRegion, data};
    return CornerCut::drawOwnItems(w, CornerCut::Layer::Below, paint)
        && KWin::OffscreenEffect::drawWindow(renderTarget, viewport, w, mask, deviceRegion, data)
        && CornerCut::drawOwnItems(w, CornerCut::Layer::Above, paint);
}

}
