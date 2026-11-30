#pragma once

#include "config/types.h"
#include "overview/overlayeffectshaders.h"
#include "overview/wallpaperblur.h"

#include <core/region.h>

#include <QColor>
#include <QMetaObject>
#include <QObject>
#include <QPointF>
#include <QRectF>

#include <cstdint>
#include <memory>
#include <unordered_map>

namespace KWin
{
class EffectWindow;
class GLFramebuffer;
class GLShader;
class GLTexture;
class RenderTarget;
class RenderViewport;
}

namespace Konveyor
{

class AccentColor;

struct OverlayTarget
{
    const KWin::RenderTarget &renderTarget;
    const KWin::RenderViewport &viewport;
    KWin::Region deviceRegion;
};

struct OverlayShape
{
    QRectF rect;
    Config::CornerRadius radius;
    double thickness = 0;
    double feather = 1;
    QColor color;
    double alpha = 1;
    QRectF clip;
};

struct OverlayChevron
{
    QPointF tip;
    QPointF direction;
    double span = 0;
    double thickness = 0;
    QColor color;
    double alpha = 1;
};

struct OverlayTexture
{
    QRectF rect;
    QRectF source;
    Config::CornerRadius radius;
    double brightness = 1;
    double opacity = 1;
};

struct OverlayGlow
{
    QRectF rect;
    Config::CornerRadius radius;
    double reach = 0;
    QColor color;
    double alpha = 1;
    bool inside = false;
    QRectF clip;
};

struct OverlayVignette
{
    QRectF output;
    double strength = 0;
    double radius = 0;
    double softness = 1;
    Config::VignetteShape shape = Config::VignetteShape::Ellipse;
    QColor color;
};

struct OverlayAmbient
{
    QRectF output;
    QPointF pan;
    double seconds = 0;
    Config::AmbientStyle style = Config::AmbientStyle::Stars;
    double density = 0;
    double speed = 0;
    double size = 1;
    double twinkle = 0;
    QColor color;
    double opacity = 0;
};

struct OverlayBackdrop
{
    QRectF rect;
    double blur = 0;
    double brightness = 1;
    double saturation = 1;
    QColor tint;
    double tintAlpha = 0;
};

struct OverlayCard
{
    QRectF rect;
    QRectF source;
    Config::CornerRadius radius;
    double opacity = 1;
    double blur = 0;
    double brightness = 1;
    double saturation = 1;
    QColor tint;
    double tintAlpha = 0;
    OverlayVignette vignette;
};

struct RingLook
{
    QColor color;
    double width = 0;
};

RingLook ringLookFrom(const Config::Config &config, const AccentColor &accent);

class OverlayPainter final : public QObject
{
public:
    OverlayPainter();
    ~OverlayPainter() override;
    OverlayPainter(const OverlayPainter &) = delete;
    OverlayPainter &operator=(const OverlayPainter &) = delete;

    bool load();
    void shape(const OverlayTarget &target, const OverlayShape &shape);
    void chevron(const OverlayTarget &target, const OverlayChevron &chevron);
    void texture(const OverlayTarget &target, KWin::GLTexture &texture, const OverlayTexture &look);
    void window(const OverlayTarget &target, KWin::EffectWindow *window, const QRectF &rect, const QRectF &clip, double opacity);
    KWin::GLTexture *wallpaper(const OverlayTarget &target, KWin::EffectWindow *desktop);
    void glow(const OverlayTarget &target, const OverlayGlow &glow);
    void vignette(const OverlayTarget &target, const OverlayVignette &vignette);
    void ambient(const OverlayTarget &target, const OverlayAmbient &ambient);
    bool blurredWallpaper(const OverlayTarget &target, KWin::EffectWindow *desktop, const OverlayBackdrop &look);
    bool wallpaperCard(const OverlayTarget &target, KWin::EffectWindow *desktop, const OverlayCard &card);
    void release();

private:
    struct Wallpaper
    {
        std::unique_ptr<KWin::GLTexture> texture;
        std::unique_ptr<KWin::GLFramebuffer> framebuffer;
        QMetaObject::Connection damage;
        bool dirty = true;
        std::uint64_t generation = 0;
        std::unique_ptr<WallpaperBlur> blur;
    };

    Wallpaper *captured(const OverlayTarget &target, KWin::EffectWindow *desktop);
    bool capture(const OverlayTarget &target, KWin::EffectWindow *desktop, Wallpaper &wallpaper);
    WallpaperBlur *blurOf(Wallpaper &wallpaper);
    void forget(KWin::EffectWindow *window);

    std::unique_ptr<KWin::GLShader> m_shapeShader;
    std::unique_ptr<KWin::GLShader> m_textureShader;
    std::unordered_map<KWin::EffectWindow *, Wallpaper> m_wallpapers;
    OverlayEffectShaders m_effects;
    std::uint64_t m_captures = 0;
    QMetaObject::Connection m_deleted;
    bool m_failed = false;
};

}
