#include "layout/engine/engineprivate.h"

#include "config/log.h"

namespace Konveyor::Layout
{

void Engine::setLayoutFocused(bool focused)
{
    if (d->layoutFocused != focused) {
        d->layoutFocused = focused;
        d->refresh();
    }
}

void Engine::setWindowFullscreen(WindowId id, bool fullscreen)
{
    qCInfo(lcKonveyor) << "konveyor: layout fullscreen for window" << id << "=" << fullscreen
                       << "known =" << (d->workspaceOf(id) != nullptr);
    if (fullscreen) {
        d->dropDraggedWindow(id);
    }
    if (Workspace *workspace = d->workspaceOf(id)) {
        Tile *tile = workspace->tileFor(id);
        const bool keepPresentation = !fullscreen && !workspace->isFloating(id) && !tile->returnsToFloating
            && tile->window().requestedMode() == WindowMode::Fullscreen && d->isLockedToOutputSize(id);
        if (keepPresentation) {
            d->presentOverOutput(id);
        } else {
            workspace->setFullscreen(id, fullscreen);
        }
        d->refresh();
    }
}

void Engine::toggleWindowFillWidth(WindowId id)
{
    qCInfo(lcKonveyor) << "konveyor: toggling fill width for window" << id;
    d->focusWindow(id);
    if (Workspace *workspace = d->workspaceOf(id)) {
        workspace->toggleFillWidth(id);
        d->refresh();
    }
}

void Engine::setWindowUrgent(WindowId id, bool urgent)
{
    if (Tile *tile = d->tileOf(id)) {
        tile->window().setUrgent(urgent);
        d->refresh();
    }
}

}
