#pragma once

#include <compositor.h>
#include <effect/effect.h>
#include <scene/scene.h>

#include <functional>
#include <type_traits>
#include <utility>

namespace Konveyor::KWinPaint
{

using ScreenResult = decltype(std::declval<KWin::Effect &>().paintScreen(std::declval<const KWin::RenderTarget &>(),
    std::declval<const KWin::RenderViewport &>(), 0, std::declval<const KWin::Region &>(), std::declval<KWin::LogicalOutput *>()));

using WindowResult = decltype(std::declval<KWin::Effect &>().drawWindow(std::declval<const KWin::RenderTarget &>(),
    std::declval<const KWin::RenderViewport &>(), std::declval<KWin::EffectWindow *>(), 0, std::declval<const KWin::Region &>(),
    std::declval<KWin::WindowPaintData &>()));

template<typename Call> bool completed(Call &&call)
{
    if constexpr (std::is_void_v<std::invoke_result_t<Call>>) {
        std::forward<Call>(call)();
        return true;
    } else {
        return std::forward<Call>(call)();
    }
}

template<typename Scene, typename Compositor = KWin::Compositor> auto *itemRenderer(Scene *scene)
{
    if constexpr (requires { scene->renderer(Compositor::self()->primaryDevice()); }) {
        return scene->renderer(Compositor::self()->primaryDevice());
    } else {
        return scene->renderer();
    }
}

}
