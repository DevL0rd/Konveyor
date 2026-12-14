#pragma once

#include "layout/engine/engine.h"

#include <scene/borderradius.h>

#include <QHash>
#include <QList>
#include <QMetaObject>
#include <QPointer>
#include <QSize>

#include <memory>
#include <optional>
#include <unordered_map>

namespace KWin
{
class EffectWindow;
class GLFramebuffer;
class GLShader;
class GLTexture;
class Item;
class Region;
class RenderTarget;
class RenderViewport;
class Window;
class WindowPaintData;
}

namespace Konveyor
{

class CornerCut
{
public:
    CornerCut();
    ~CornerCut();
    CornerCut(const CornerCut &) = delete;
    CornerCut &operator=(const CornerCut &) = delete;

    struct Retarget
    {
        QList<KWin::EffectWindow *> dropped;
        QList<KWin::EffectWindow *> changed;
    };

    struct Paint
    {
        const KWin::RenderTarget &renderTarget;
        const KWin::RenderViewport &viewport;
        const KWin::Region &deviceRegion;
        const KWin::WindowPaintData &data;
    };

    static std::optional<KWin::BorderRadius> wanted(const KWin::Window *window, const Layout::WindowState &state);
    Retarget retarget(const QHash<KWin::EffectWindow *, KWin::BorderRadius> &cuts);
    void forget(KWin::EffectWindow *window);
    bool isEmpty() const;
    bool contains(KWin::EffectWindow *window) const;
    void hold(KWin::EffectWindow *window);
    void release(KWin::EffectWindow *window);
    bool drawDecoration(KWin::EffectWindow *window, const Paint &paint);

private:
    struct Cut
    {
        KWin::BorderRadius radius;
        QPointer<KWin::Item> decoration;
        QMetaObject::Connection damage;
        std::unique_ptr<KWin::GLTexture> texture;
        std::unique_ptr<KWin::GLFramebuffer> framebuffer;
    };

    bool load();
    static void show(Cut &cut);
    bool capture(Cut &cut, const QSize &size, const QSizeF &frame, const Paint &paint);
    static int upload(const Cut &cut, const QSizeF &frame, double scale);
    void bindUniforms(KWin::EffectWindow *window, const Cut &cut, const QSize &size, const Paint &paint);

    std::unordered_map<KWin::EffectWindow *, Cut> m_cuts;
    std::unique_ptr<KWin::GLShader> m_shader;
    bool m_failed = false;
};

}
