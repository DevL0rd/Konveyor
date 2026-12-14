#pragma once

#include "layout/engine/engine.h"

#include <scene/borderradius.h>

#include <QHash>
#include <QList>

#include <memory>
#include <optional>

namespace KWin
{
class EffectWindow;
class GLShader;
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

    enum class Layer
    {
        Below,
        Above,
    };

    struct Retarget
    {
        QList<KWin::EffectWindow *> dropped;
        QList<KWin::EffectWindow *> changed;
    };

    static std::optional<KWin::BorderRadius> wanted(const KWin::Window *window, const Layout::WindowState &state);
    Retarget retarget(const QHash<KWin::EffectWindow *, KWin::BorderRadius> &cuts);
    void forget(KWin::EffectWindow *window);
    bool isEmpty() const;
    bool contains(KWin::EffectWindow *window) const;
    KWin::GLShader *prepare(KWin::EffectWindow *window, const KWin::RenderViewport &viewport);
    struct Paint
    {
        const KWin::RenderTarget &renderTarget;
        const KWin::RenderViewport &viewport;
        int mask;
        const KWin::Region &deviceRegion;
        const KWin::WindowPaintData &data;
    };

    static bool drawOwnItems(KWin::EffectWindow *window, Layer layer, const Paint &paint);

private:
    bool load();

    QHash<KWin::EffectWindow *, KWin::BorderRadius> m_cuts;
    std::unique_ptr<KWin::GLShader> m_shader;
    bool m_failed = false;
};

}
