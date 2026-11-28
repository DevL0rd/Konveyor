#pragma once

#include "layout/overview/stackgeometry.h"
#include "overview/overviewsystem.h"

#include <QColor>
#include <QMetaObject>
#include <QObject>
#include <QRectF>

#include <memory>
#include <unordered_map>

namespace KWin
{
class EffectWindow;
class GLFramebuffer;
class GLShader;
class GLTexture;
}

namespace Konveyor
{

struct BackdropLook
{
    double t = 0;
    double dim = 0;
    QColor accent;
};

class OverviewPainter final : public QObject
{
public:
    OverviewPainter();
    ~OverviewPainter() override;

    bool paintBackdrop(WindowPaint &paint, const Layout::StackResult &stack, const BackdropLook &look);
    void release();

private:
    struct Wallpaper
    {
        std::unique_ptr<KWin::GLTexture> texture;
        std::unique_ptr<KWin::GLFramebuffer> framebuffer;
        QMetaObject::Connection damage;
        bool dirty = true;
    };

    bool load();
    Wallpaper *wallpaperFor(const WindowPaint &paint);
    void drawCard(const WindowPaint &paint, const Layout::PlacedCard &card, const Wallpaper &wallpaper, const BackdropLook &look);
    void forget(KWin::EffectWindow *window);

    std::unique_ptr<KWin::GLShader> m_texturedShader;
    std::unique_ptr<KWin::GLShader> m_shapeShader;
    std::unordered_map<KWin::EffectWindow *, Wallpaper> m_wallpapers;
    bool m_failed = false;
};

}
