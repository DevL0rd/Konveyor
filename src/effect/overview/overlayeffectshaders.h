#pragma once

#include <array>
#include <cstddef>
#include <memory>

namespace KWin
{
class GLShader;
}

namespace Konveyor
{

enum class EffectShader : std::size_t
{
    Glow,
    Vignette,
    Ambient,
    Backdrop,
    Card,
    BlurDown,
    BlurUp,
    Count
};

class OverlayEffectShaders final
{
public:
    OverlayEffectShaders();
    ~OverlayEffectShaders();
    OverlayEffectShaders(const OverlayEffectShaders &) = delete;
    OverlayEffectShaders &operator=(const OverlayEffectShaders &) = delete;

    KWin::GLShader *shader(EffectShader which);
    bool loaded() const;
    void release();

private:
    static constexpr std::size_t kCount = static_cast<std::size_t>(EffectShader::Count);
    std::array<std::unique_ptr<KWin::GLShader>, kCount> m_shaders;
    std::array<bool, kCount> m_failed {};
};

}
