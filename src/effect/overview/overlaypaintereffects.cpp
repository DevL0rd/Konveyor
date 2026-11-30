#include "overview/overlaydraw.h"
#include "overview/overlaypainter.h"

#include <core/colorspace.h>
#include <core/rendertarget.h>
#include <core/renderviewport.h>
#include <opengl/glshader.h>
#include <opengl/glshadermanager.h>
#include <opengl/gltexture.h>

#include <QVector2D>
#include <QVector3D>

#include <algorithm>

namespace Konveyor
{

namespace
{

class EffectDraw
{
public:
    EffectDraw(const OverlayTarget &target, KWin::GLShader &shader, const std::shared_ptr<KWin::ColorDescription> &source)
        : m_binder(&shader)
    {
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        shader.setUniform(KWin::GLShader::Mat4Uniform::ModelViewProjectionMatrix, target.viewport.projectionMatrix());
        shader.setColorspaceUniforms(source, target.renderTarget.colorDescription(), KWin::RenderingIntent::Perceptual);
    }
    ~EffectDraw() { glDisable(GL_BLEND); }
    EffectDraw(const EffectDraw &) = delete;
    EffectDraw &operator=(const EffectDraw &) = delete;

private:
    KWin::ShaderBinder m_binder;
};

QVector3D luminanceOf(const KWin::ColorDescription &description)
{
    const QVector3D weights = description.containerColorimetry().toXYZ().row(1).toVector3D();
    return weights / (weights.x() + weights.y() + weights.z());
}

struct BlurLook
{
    double blur = 0;
    double brightness = 1;
    double saturation = 1;
    QColor tint;
    double tintAlpha = 0;
};

QVector4D destinationColour(const QColor &color, double alpha, const KWin::ColorDescription &destination)
{
    const QVector3D mapped = KWin::ColorDescription::sRGB->mapTo(
        QVector3D(color.redF(), color.greenF(), color.blueF()), destination, KWin::RenderingIntent::Perceptual);
    return QVector4D(mapped, static_cast<float>(alpha));
}

void setBlurUniforms(KWin::GLShader &shader, const BlurLook &look, const KWin::ColorDescription &destination)
{
    const double amount = std::min(look.blur, 1.0);
    shader.setUniform("mild", 0);
    shader.setUniform("strong", 1);
    shader.setUniform("strongMix", static_cast<float>(std::max(0.0, 2.0 * amount - 1.0)));
    shader.setUniform("blurAlpha", static_cast<float>(std::min(1.0, 2.0 * amount)));
    shader.setUniform("brightness", static_cast<float>(look.brightness));
    shader.setUniform("saturation", static_cast<float>(look.saturation));
    shader.setUniform("luminance", luminanceOf(destination));
    shader.setUniform("tint", destinationColour(look.tint, look.tint.alphaF() * look.tintAlpha, destination));
}

void bindBlur(KWin::GLTexture &mild, KWin::GLTexture &strong)
{
    glActiveTexture(GL_TEXTURE1);
    strong.bind();
    glActiveTexture(GL_TEXTURE0);
    mild.bind();
}

void unbindBlur(KWin::GLTexture &mild, KWin::GLTexture &strong)
{
    mild.unbind();
    glActiveTexture(GL_TEXTURE1);
    strong.unbind();
    glActiveTexture(GL_TEXTURE0);
}

}

void OverlayPainter::glow(const OverlayTarget &target, const OverlayGlow &glow)
{
    const double alpha = glow.color.alphaF() * glow.alpha;
    if (alpha <= 0.0 || glow.reach <= 0.0 || glow.rect.isEmpty()) {
        return;
    }
    const QRectF bounds = glow.rect.adjusted(-glow.reach, -glow.reach, glow.reach, glow.reach);
    const KWin::Region scissor = Overlay::scissorFor(target, bounds.intersected(glow.clip));
    if (scissor.isEmpty()) {
        return;
    }
    KWin::GLShader *shader = m_effects.shader(EffectShader::Glow);
    if (!shader) {
        return;
    }
    const double scale = target.viewport.scale();
    const EffectDraw draw(target, *shader, KWin::ColorDescription::sRGB);
    Overlay::setBox(*shader, Overlay::toDevice(glow.rect, scale), glow.radius, scale);
    shader->setUniform("reach", static_cast<float>(glow.reach * scale));
    shader->setUniform("inside", glow.inside ? 1 : 0);
    shader->setUniform("glowColor", Overlay::colourOf(glow.color, glow.alpha));
    Overlay::render(Overlay::toDevice(bounds, scale), QRectF(0, 0, 1, 1), QMatrix4x4(), scissor);
}

void OverlayPainter::vignette(const OverlayTarget &target, const OverlayVignette &vignette)
{
    if (vignette.color.alphaF() * vignette.strength <= 0.0 || vignette.output.isEmpty()) {
        return;
    }
    const KWin::Region scissor = Overlay::scissorFor(target, vignette.output);
    if (scissor.isEmpty()) {
        return;
    }
    KWin::GLShader *shader = m_effects.shader(EffectShader::Vignette);
    if (!shader) {
        return;
    }
    const QRectF device = Overlay::toDevice(vignette.output, target.viewport.scale());
    const EffectDraw draw(target, *shader, KWin::ColorDescription::sRGB);
    shader->setUniform("halfSize", QVector2D(device.width() / 2.0, device.height() / 2.0));
    shader->setUniform("vignetteColor", Overlay::colourOf(vignette.color, 1.0));
    shader->setUniform("strength", static_cast<float>(vignette.strength));
    shader->setUniform("radius", static_cast<float>(vignette.radius));
    shader->setUniform("softness", static_cast<float>(vignette.softness));
    shader->setUniform("edges", vignette.shape == Config::VignetteShape::Edges ? 1 : 0);
    Overlay::render(device, QRectF(0, 0, 1, 1), QMatrix4x4(), scissor);
}

void OverlayPainter::ambient(const OverlayTarget &target, const OverlayAmbient &ambient)
{
    const double alpha = ambient.color.alphaF() * ambient.opacity;
    if (alpha <= 0.0 || ambient.density <= 0.0 || ambient.size <= 0.0 || ambient.output.isEmpty()) {
        return;
    }
    const KWin::Region scissor = Overlay::scissorFor(target, ambient.output);
    if (scissor.isEmpty()) {
        return;
    }
    KWin::GLShader *shader = m_effects.shader(EffectShader::Ambient);
    if (!shader) {
        return;
    }
    const double scale = target.viewport.scale();
    const EffectDraw draw(target, *shader, KWin::ColorDescription::sRGB);
    shader->setUniform("particleColor", Overlay::colourOf(ambient.color, ambient.opacity));
    shader->setUniform("centre", QVector2D(ambient.output.center()));
    shader->setUniform("pixel", static_cast<float>(1.0 / scale));
    shader->setUniform("pan", QVector2D(ambient.pan));
    shader->setUniform("seconds", static_cast<float>(ambient.seconds));
    shader->setUniform("motes", ambient.style == Config::AmbientStyle::Motes ? 1 : 0);
    shader->setUniform("density", static_cast<float>(ambient.density));
    shader->setUniform("speed", static_cast<float>(ambient.speed));
    shader->setUniform("size", static_cast<float>(ambient.size));
    shader->setUniform("twinkle", static_cast<float>(ambient.twinkle));
    Overlay::render(Overlay::toDevice(ambient.output, scale), QRectF(0, 0, 1, 1), QMatrix4x4(), scissor);
}

WallpaperBlur *OverlayPainter::blurOf(Wallpaper &wallpaper)
{
    if (!wallpaper.blur) {
        wallpaper.blur = std::make_unique<WallpaperBlur>();
    }
    return wallpaper.blur->update(m_effects, *wallpaper.texture, wallpaper.generation) ? wallpaper.blur.get() : nullptr;
}

bool OverlayPainter::blurredWallpaper(const OverlayTarget &target, KWin::EffectWindow *desktop, const OverlayBackdrop &look)
{
    if (look.rect.isEmpty()) {
        return true;
    }
    if (look.blur <= 0.0) {
        shape(target, {look.rect, {}, 0.0, 1.0, look.tint, look.tintAlpha, look.rect});
        return true;
    }
    const KWin::Region scissor = Overlay::scissorFor(target, look.rect);
    if (scissor.isEmpty()) {
        return true;
    }
    KWin::GLShader *shader = m_effects.shader(EffectShader::Backdrop);
    Wallpaper *wallpaper = shader ? captured(target, desktop) : nullptr;
    const WallpaperBlur *blur = wallpaper ? blurOf(*wallpaper) : nullptr;
    if (!blur) {
        return false;
    }
    const std::shared_ptr<KWin::ColorDescription> &destination = target.renderTarget.colorDescription();
    const EffectDraw draw(target, *shader, destination);
    setBlurUniforms(*shader, {look.blur, look.brightness, look.saturation, look.tint, look.tintAlpha}, *destination);
    bindBlur(blur->mild(), blur->strong());
    Overlay::render(Overlay::toDevice(look.rect, target.viewport.scale()), QRectF(0, 0, 1, 1), blur->matrix(), scissor);
    unbindBlur(blur->mild(), blur->strong());
    return true;
}

bool OverlayPainter::wallpaperCard(const OverlayTarget &target, KWin::EffectWindow *desktop, const OverlayCard &card)
{
    if (card.opacity <= 0.0 || card.rect.isEmpty() || card.source.isEmpty()) {
        return true;
    }
    const KWin::Region scissor = Overlay::scissorFor(target, card.rect);
    if (scissor.isEmpty()) {
        return true;
    }
    KWin::GLShader *shader = m_effects.shader(EffectShader::Card);
    Wallpaper *wallpaper = shader ? captured(target, desktop) : nullptr;
    if (!wallpaper) {
        return false;
    }
    const WallpaperBlur *blur = card.blur > 0.0 ? blurOf(*wallpaper) : nullptr;
    if (card.blur > 0.0 && !blur) {
        return false;
    }
    const double scale = target.viewport.scale();
    const QRectF device = Overlay::toDevice(card.rect, scale);
    const QRectF shade = Overlay::toDevice(card.vignette.output, scale);
    const std::shared_ptr<KWin::ColorDescription> &destination = target.renderTarget.colorDescription();
    const EffectDraw draw(target, *shader, destination);
    setBlurUniforms(*shader, {card.blur, card.brightness, card.saturation, card.tint, card.tintAlpha}, *destination);
    Overlay::setBox(*shader, device, card.radius, scale);
    shader->setUniform("sharp", 2);
    shader->setUniform("opacity", static_cast<float>(card.opacity));
    shader->setUniform("vignetteCentre", QVector2D(shade.center() - device.center()));
    shader->setUniform("extent", QVector2D(shade.width() / 2.0, shade.height() / 2.0));
    shader->setUniform("vignetteColor", destinationColour(card.vignette.color, card.vignette.color.alphaF(), *destination));
    shader->setUniform("strength", static_cast<float>(card.vignette.strength));
    shader->setUniform("radius", static_cast<float>(card.vignette.radius));
    shader->setUniform("softness", static_cast<float>(card.vignette.softness));
    shader->setUniform("edges", card.vignette.shape == Config::VignetteShape::Edges ? 1 : 0);
    KWin::GLTexture &sharp = *wallpaper->texture;
    glActiveTexture(GL_TEXTURE2);
    sharp.bind();
    glActiveTexture(GL_TEXTURE0);
    bindBlur(blur ? blur->mild() : sharp, blur ? blur->strong() : sharp);
    Overlay::render(device, card.source, sharp.matrix(KWin::NormalizedCoordinates), scissor);
    unbindBlur(blur ? blur->mild() : sharp, blur ? blur->strong() : sharp);
    glActiveTexture(GL_TEXTURE2);
    sharp.unbind();
    glActiveTexture(GL_TEXTURE0);
    return true;
}

}
