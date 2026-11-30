#include "overview/overlayeffectshaders.h"

#include "config/log.h"
#include "overview/overlaydraw.h"

#include <opengl/glshader.h>
#include <opengl/glshadermanager.h>

#include <QByteArray>

namespace Konveyor
{

namespace
{

constexpr const char kManagedHead[] = R"glsl(#version 140
#include "colormanagement.glsl"
in vec2 uv;
in vec2 local;
out vec4 fragColor;
float ditherNoise()
{
    return fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5;
}
vec4 managed(vec3 colour, float alpha)
{
    float dithered = alpha > 0.0 ? clamp(alpha + ditherNoise() / 255.0, 0.0, 1.0) : 0.0;
    return nitsToDestinationEncoding(sourceEncodingToNitsInDestinationColorspace(vec4(colour * dithered, dithered)));
}
)glsl";

constexpr const char kGlowMain[] = R"glsl(
uniform vec4 glowColor;
uniform float reach;
uniform int inside;
void main()
{
    float d = boxDistance(local);
    float sigma = 0.5 * reach;
    float tail = exp(-4.0);
    float falloff = max(exp(-(d * d) / (sigma * sigma)) - tail, 0.0) / (1.0 - tail);
    float coverage = d > 0.0 ? falloff : float(inside);
    if (inside == 0) {
        coverage *= clamp(d + 0.5, 0.0, 1.0);
    }
    fragColor = managed(glowColor.rgb, glowColor.a * coverage);
}
)glsl";

constexpr const char kVignetteMain[] = R"glsl(
uniform vec2 halfSize;
uniform vec4 vignetteColor;
uniform float strength;
uniform float radius;
uniform float softness;
uniform int edges;
void main()
{
    vec2 p = abs(local);
    float border = min(halfSize.x - p.x, halfSize.y - p.y) / min(halfSize.x, halfSize.y);
    float d = edges == 1 ? 1.0 - border : length(local / halfSize);
    fragColor = managed(vignetteColor.rgb, vignetteColor.a * strength * smoothstep(radius, radius + softness, d));
}
)glsl";

constexpr const char kAmbientMain[] = R"glsl(
uniform vec4 particleColor;
uniform vec2 centre;
uniform float pixel;
uniform vec2 pan;
uniform float seconds;
uniform int motes;
uniform float density;
uniform float speed;
uniform float size;
uniform float twinkle;
uint mixBits(uint x)
{
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}
float random(ivec2 cell, int layer, int salt)
{
    uint h = mixBits(uint(cell.x) * 1597334677U ^ mixBits(uint(cell.y) * 3812015801U ^ uint(layer * 16 + salt)));
    return float(h) / 4294967295.0;
}
float layerValue(vec2 world, int layer)
{
    float depth = float(layer + 1) / 3.0;
    float parallax = layer == 0 ? 0.15 : (layer == 1 ? 0.35 : 0.6);
    float scale = 0.6 + 0.2 * float(layer);
    float weight = 0.55 + 0.225 * float(layer);
    float presence = density * (0.5 - 0.15 * float(layer));
    float radius = motes == 1 ? 2.0 * size * scale : 0.7 * size * scale;
    float extent = motes == 1 ? radius : 6.0 * radius;
    float cellSize = max(72.0 + 44.0 * float(layer), 4.0 * extent + 4.0 * pixel);
    vec2 velocity = motes == 1 ? vec2(0.1, 1.0) * 24.0 : vec2(1.0, 0.3) * 6.0;
    vec2 q = world + pan * parallax + seconds * speed * depth * velocity;
    ivec2 cell = ivec2(floor(q / cellSize));
    if (random(cell, layer, 0) >= presence) {
        return 0.0;
    }
    float margin = (extent + pixel) / cellSize;
    vec2 spot = (vec2(cell) + vec2(margin) + (1.0 - 2.0 * margin) * vec2(random(cell, layer, 1), random(cell, layer, 2))) * cellSize;
    float d = length(q - spot);
    float own = radius * (0.6 + 0.8 * random(cell, layer, 3));
    float phase = 6.2831853 * random(cell, layer, 4);
    float rate = 0.6 + 1.2 * random(cell, layer, 5);
    float shimmer = 1.0 - twinkle * (0.5 + 0.5 * sin(seconds * rate + phase));
    float shape;
    if (motes == 1) {
        shape = 0.6 * (1.0 - smoothstep(0.55 * own, own, d));
    } else {
        float core = 1.0 - smoothstep(own - pixel, own + pixel, d);
        float halo = 0.3 * exp(-(d * d) / (8.0 * own * own));
        shape = core + halo;
    }
    return shape * shimmer * weight * (0.6 + 0.4 * random(cell, layer, 6));
}
void main()
{
    vec2 world = centre + local * pixel;
    float value = layerValue(world, 0) + layerValue(world, 1) + layerValue(world, 2);
    fragColor = managed(particleColor.rgb, particleColor.a * clamp(value, 0.0, 1.0));
}
)glsl";

constexpr const char kBackdropMain[] = R"glsl(
uniform sampler2D mild;
uniform sampler2D strong;
uniform float strongMix;
uniform float blurAlpha;
uniform float brightness;
uniform float saturation;
uniform vec3 luminance;
uniform vec4 tint;
void main()
{
    vec4 colour = sourceEncodingToNitsInDestinationColorspace(mix(texture(mild, uv), texture(strong, uv), strongMix));
    float y = dot(colour.rgb, luminance);
    colour.rgb = mix(vec3(y), colour.rgb, saturation) * brightness;
    colour *= blurAlpha;
    vec4 wash = sourceEncodingToNitsInDestinationColorspace(vec4(tint.rgb * tint.a, tint.a));
    vec4 result = nitsToDestinationEncoding(wash + (1.0 - wash.a) * colour);
    result.rgb = clamp(result.rgb + vec3(ditherNoise() / 255.0) * result.a, vec3(0.0), vec3(result.a));
    fragColor = result;
}
)glsl";

constexpr const char kCardMain[] = R"glsl(
uniform sampler2D sharp;
uniform sampler2D mild;
uniform sampler2D strong;
uniform float strongMix;
uniform float blurAlpha;
uniform float brightness;
uniform float saturation;
uniform vec3 luminance;
uniform vec4 tint;
uniform float opacity;
uniform vec2 vignetteCentre;
uniform vec2 extent;
uniform vec4 vignetteColor;
uniform float strength;
uniform float radius;
uniform float softness;
uniform int edges;
void main()
{
    vec4 base = sourceEncodingToNitsInDestinationColorspace(texture(sharp, uv));
    vec4 blurred = sourceEncodingToNitsInDestinationColorspace(mix(texture(mild, uv), texture(strong, uv), strongMix));
    vec4 colour = mix(base, blurred, blurAlpha);
    float y = dot(colour.rgb, luminance);
    colour.rgb = mix(vec3(y), colour.rgb, saturation) * brightness;
    vec4 wash = sourceEncodingToNitsInDestinationColorspace(vec4(tint.rgb * tint.a, tint.a));
    vec4 result = nitsToDestinationEncoding(wash + (1.0 - wash.a) * colour);
    vec2 point = local - vignetteCentre;
    vec2 p = abs(point);
    float border = min(extent.x - p.x, extent.y - p.y) / min(extent.x, extent.y);
    float d = edges == 1 ? 1.0 - border : length(point / extent);
    float shade = vignetteColor.a * strength * smoothstep(radius, radius + softness, d);
    result.rgb = mix(result.rgb, vignetteColor.rgb * result.a, shade);
    result *= clamp(0.5 - boxDistance(local), 0.0, 1.0) * opacity;
    result.rgb = clamp(result.rgb + vec3(ditherNoise() / 255.0) * result.a, vec3(0.0), vec3(result.a));
    fragColor = result;
}
)glsl";

constexpr const char kBlurHead[] = R"glsl(#version 140
in vec2 uv;
in vec2 local;
out vec4 fragColor;
uniform sampler2D sampler;
uniform vec2 halfpixel;
uniform float offset;
)glsl";

constexpr const char kBlurDownMain[] = R"glsl(
void main()
{
    vec2 h = halfpixel * offset;
    vec4 sum = texture(sampler, uv) * 4.0;
    sum += texture(sampler, uv - h);
    sum += texture(sampler, uv + h);
    sum += texture(sampler, uv + vec2(h.x, -h.y));
    sum += texture(sampler, uv - vec2(h.x, -h.y));
    fragColor = sum / 8.0;
}
)glsl";

constexpr const char kBlurUpMain[] = R"glsl(
void main()
{
    vec2 h = halfpixel * offset;
    vec4 sum = texture(sampler, uv + vec2(-2.0 * h.x, 0.0));
    sum += texture(sampler, uv + vec2(-h.x, h.y)) * 2.0;
    sum += texture(sampler, uv + vec2(0.0, 2.0 * h.y));
    sum += texture(sampler, uv + vec2(h.x, h.y)) * 2.0;
    sum += texture(sampler, uv + vec2(2.0 * h.x, 0.0));
    sum += texture(sampler, uv + vec2(h.x, -h.y)) * 2.0;
    sum += texture(sampler, uv + vec2(0.0, -2.0 * h.y));
    sum += texture(sampler, uv + vec2(-h.x, -h.y)) * 2.0;
    fragColor = sum / 12.0;
}
)glsl";

struct ShaderSource
{
    const char *name;
    QByteArray fragment;
};

ShaderSource sourceOf(EffectShader which)
{
    switch (which) {
    case EffectShader::Glow:
        return {"glow", QByteArray(kManagedHead) + Overlay::kBoxDistance + kGlowMain};
    case EffectShader::Vignette:
        return {"vignette", QByteArray(kManagedHead) + kVignetteMain};
    case EffectShader::Ambient:
        return {"ambient", QByteArray(kManagedHead) + kAmbientMain};
    case EffectShader::Backdrop:
        return {"backdrop", QByteArray(kManagedHead) + kBackdropMain};
    case EffectShader::Card:
        return {"card", QByteArray(kManagedHead) + Overlay::kBoxDistance + kCardMain};
    case EffectShader::BlurDown:
        return {"blur down", QByteArray(kBlurHead) + kBlurDownMain};
    case EffectShader::BlurUp:
        return {"blur up", QByteArray(kBlurHead) + kBlurUpMain};
    case EffectShader::Count:
        break;
    }
    qFatal("overview effect shader requested with an invalid kind");
}

}

OverlayEffectShaders::OverlayEffectShaders() = default;

OverlayEffectShaders::~OverlayEffectShaders() = default;

KWin::GLShader *OverlayEffectShaders::shader(EffectShader which)
{
    const auto index = static_cast<std::size_t>(which);
    std::unique_ptr<KWin::GLShader> &slot = m_shaders.at(index);
    if (slot || m_failed.at(index)) {
        return slot.get();
    }
    const ShaderSource source = sourceOf(which);
    slot = KWin::ShaderManager::instance()->generateCustomShader({}, Overlay::kVertexSource, source.fragment);
    if (!slot) {
        m_failed.at(index) = true;
        qCWarning(lcKonveyor) << "overview effect shader" << source.name << "failed to build, that effect stays off this session";
    }
    return slot.get();
}

bool OverlayEffectShaders::loaded() const
{
    for (const std::unique_ptr<KWin::GLShader> &slot : m_shaders) {
        if (slot) {
            return true;
        }
    }
    return false;
}

void OverlayEffectShaders::release()
{
    for (std::unique_ptr<KWin::GLShader> &slot : m_shaders) {
        slot.reset();
    }
}

}
