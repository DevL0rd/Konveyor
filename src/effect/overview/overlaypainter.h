#pragma once

#include "config/types.h"

#include <core/region.h>

#include <QColor>
#include <QMetaObject>
#include <QObject>
#include <QPointF>
#include <QRectF>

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
    void release();

private:
    struct Wallpaper
    {
        std::unique_ptr<KWin::GLTexture> texture;
        std::unique_ptr<KWin::GLFramebuffer> framebuffer;
        QMetaObject::Connection damage;
        bool dirty = true;
    };

    bool capture(const OverlayTarget &target, KWin::EffectWindow *desktop, Wallpaper &wallpaper);
    void forget(KWin::EffectWindow *window);

    std::unique_ptr<KWin::GLShader> m_shapeShader;
    std::unique_ptr<KWin::GLShader> m_textureShader;
    std::unordered_map<KWin::EffectWindow *, Wallpaper> m_wallpapers;
    QMetaObject::Connection m_deleted;
    bool m_failed = false;
};

}
