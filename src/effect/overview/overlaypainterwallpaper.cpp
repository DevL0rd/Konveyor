#include "overview/overlaypainter.h"

#include "config/log.h"
#include "kwin/paintresult.h"

#include <core/rendertarget.h>
#include <core/renderviewport.h>
#include <effect/effecthandler.h>
#include <effect/effectwindow.h>
#include <opengl/glframebuffer.h>
#include <opengl/gltexture.h>

#include <cmath>

namespace Konveyor
{

KWin::GLTexture *OverlayPainter::wallpaper(const OverlayTarget &target, KWin::EffectWindow *desktop)
{
    Wallpaper *wallpaper = captured(target, desktop);
    return wallpaper ? wallpaper->texture.get() : nullptr;
}

OverlayPainter::Wallpaper *OverlayPainter::captured(const OverlayTarget &target, KWin::EffectWindow *desktop)
{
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
    if (!capture(target, desktop, wallpaper)) {
        return nullptr;
    }
    return &wallpaper;
}

bool OverlayPainter::capture(const OverlayTarget &target, KWin::EffectWindow *desktop, Wallpaper &wallpaper)
{
    const QRectF geometry = desktop->frameGeometry();
    const double scale = target.viewport.scale();
    const QSize size(std::lround(geometry.width() * scale), std::lround(geometry.height() * scale));
    if (size.isEmpty()) {
        qCWarning(lcKonveyor) << "overview overlay wallpaper window has an empty frame:" << desktop->caption();
        return false;
    }
    if (!wallpaper.texture || wallpaper.texture->size() != size) {
        wallpaper.framebuffer.reset();
        wallpaper.texture = KWin::GLTexture::allocate(GL_RGBA8, size);
        if (!wallpaper.texture) {
            qCWarning(lcKonveyor) << "overview overlay could not allocate a wallpaper texture of" << size;
            return false;
        }
        wallpaper.texture->setFilter(GL_LINEAR);
        wallpaper.texture->setWrapMode(GL_CLAMP_TO_EDGE);
        wallpaper.framebuffer = std::make_unique<KWin::GLFramebuffer>(wallpaper.texture.get());
        if (!wallpaper.framebuffer->valid()) {
            qCWarning(lcKonveyor) << "overview overlay could not create a wallpaper framebuffer of" << size;
            wallpaper.framebuffer.reset();
            wallpaper.texture.reset();
            return false;
        }
        wallpaper.dirty = true;
    }
    if (!wallpaper.dirty) {
        return true;
    }
    KWin::RenderTarget capture(wallpaper.framebuffer.get(), target.renderTarget.colorDescription());
    const KWin::RenderViewport viewport(KWin::RectF(geometry), scale, capture, QPoint());
    KWin::GLFramebuffer::pushFramebuffer(wallpaper.framebuffer.get());
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    KWin::WindowPaintData data;
    const bool drawn = KWinPaint::completed([&] {
        return KWin::effects->drawWindow(
            capture, viewport, desktop, KWin::Effect::PAINT_WINDOW_TRANSFORMED, KWin::Region::infinite(), data);
    });
    KWin::GLFramebuffer::popFramebuffer();
    if (!drawn) {
        qCWarning(lcKonveyor) << "overview overlay could not draw the wallpaper of" << desktop->caption();
        return false;
    }
    wallpaper.dirty = false;
    wallpaper.generation = ++m_captures;
    return true;
}

void OverlayPainter::forget(KWin::EffectWindow *window)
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
