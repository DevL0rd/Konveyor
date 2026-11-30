#pragma once

#include <QMatrix4x4>
#include <QSize>

#include <array>
#include <cstdint>
#include <memory>

namespace KWin
{
class GLFramebuffer;
class GLShader;
class GLTexture;
}

namespace Konveyor
{

class OverlayEffectShaders;

class WallpaperBlur final
{
public:
    WallpaperBlur();
    ~WallpaperBlur();
    WallpaperBlur(const WallpaperBlur &) = delete;
    WallpaperBlur &operator=(const WallpaperBlur &) = delete;

    bool update(OverlayEffectShaders &shaders, KWin::GLTexture &capture, std::uint64_t generation);
    KWin::GLTexture &mild() const;
    KWin::GLTexture &strong() const;
    const QMatrix4x4 &matrix() const;

private:
    struct Level
    {
        std::unique_ptr<KWin::GLTexture> texture;
        std::unique_ptr<KWin::GLFramebuffer> framebuffer;
    };

    bool allocate(const QSize &capture);
    void pass(KWin::GLShader &shader, KWin::GLTexture &from, const Level &to) const;

    std::array<Level, 5> m_levels;
    QSize m_capture;
    QMatrix4x4 m_matrix;
    std::uint64_t m_generation = 0;
};

}
