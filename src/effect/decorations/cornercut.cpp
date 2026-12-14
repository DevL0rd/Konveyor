#include "decorations/cornercut.h"

#include "config/log.h"

#include <compositor.h>
#include <core/renderviewport.h>
#include <effect/effecthandler.h>
#include <effect/effectwindow.h>
#include <opengl/glshader.h>
#include <opengl/glshadermanager.h>
#include <scene/itemrenderer.h>
#include <scene/scene.h>
#include <scene/shadowitem.h>
#include <scene/windowitem.h>
#include <window.h>

#include <QVector4D>

namespace Konveyor
{

CornerCut::CornerCut() = default;

CornerCut::~CornerCut()
{
    if (m_shader) {
        KWin::effects->makeOpenGLContextCurrent();
    }
}

std::optional<KWin::BorderRadius> CornerCut::wanted(const KWin::Window *window, const Layout::WindowState &state)
{
    if (!window->isDecorated() || !state.clipToGeometry || !state.cornerRadius) {
        return std::nullopt;
    }
    const Config::CornerRadius &radius = *state.cornerRadius;
    const KWin::BorderRadius cut(radius.topLeft, radius.topRight, radius.bottomRight, radius.bottomLeft);
    return cut.isNull() ? std::nullopt : std::optional(cut);
}

CornerCut::Retarget CornerCut::retarget(const QHash<KWin::EffectWindow *, KWin::BorderRadius> &cuts)
{
    Retarget result;
    QHash<KWin::EffectWindow *, KWin::BorderRadius> next = cuts;
    for (auto it = m_cuts.cbegin(); it != m_cuts.cend(); ++it) {
        if (it.key()->isDeleted()) {
            next.insert(it.key(), it.value());
        } else if (!cuts.contains(it.key())) {
            result.dropped.append(it.key());
        }
    }
    for (auto it = cuts.cbegin(); it != cuts.cend(); ++it) {
        const auto previous = m_cuts.constFind(it.key());
        if (previous == m_cuts.cend() || *previous != it.value()) {
            result.changed.append(it.key());
        }
    }
    m_cuts = std::move(next);
    return result;
}

void CornerCut::forget(KWin::EffectWindow *window)
{
    m_cuts.remove(window);
}

bool CornerCut::isEmpty() const
{
    return m_cuts.isEmpty();
}

bool CornerCut::contains(KWin::EffectWindow *window) const
{
    return m_cuts.contains(window);
}

bool CornerCut::load()
{
    if (m_shader) {
        return true;
    }
    if (m_failed) {
        return false;
    }
    m_shader = KWin::ShaderManager::instance()->generateCustomShader(KWin::ShaderTrait::MapTexture | KWin::ShaderTrait::Modulate
        | KWin::ShaderTrait::AdjustSaturation | KWin::ShaderTrait::TransformColorspace | KWin::ShaderTrait::RoundedCorners);
    m_failed = !m_shader;
    if (m_failed) {
        qCWarning(lcKonveyor) << "corner cut shader failed to build, decorated windows are drawn without the clip-to-geometry cut";
    }
    return !m_failed;
}

KWin::GLShader *CornerCut::prepare(KWin::EffectWindow *window, const KWin::RenderViewport &viewport)
{
    const auto cut = m_cuts.constFind(window);
    if (cut == m_cuts.cend() || !load()) {
        return nullptr;
    }
    const double scale = viewport.scale();
    const KWin::RectF frame = window->frameGeometry();
    const float halfWidth = static_cast<float>(frame.width() * scale * 0.5);
    const float halfHeight = static_cast<float>(frame.height() * scale * 0.5);
    const KWin::ShaderBinder binder(m_shader.get());
    m_shader->setUniform(KWin::GLShader::Vec4Uniform::Box, QVector4D(halfWidth, halfHeight, halfWidth, halfHeight));
    m_shader->setUniform(KWin::GLShader::Vec4Uniform::CornerRadius, cut->scaled(scale).rounded().toVector());
    return m_shader.get();
}

bool CornerCut::drawOwnItems(KWin::EffectWindow *window, Layer layer, const Paint &paint)
{
    KWin::WindowItem *item = window->windowItem();
    KWin::ItemRenderer *renderer = item->scene()->renderer(KWin::Compositor::self()->primaryDevice());
    const auto skipped = [item, layer](KWin::Item *child) {
        if (child->parentItem() != item) {
            return false;
        }
        if (child == item->windowContainer() || child == item->shadowItem()) {
            return true;
        }
        return (child->z() < 0) != (layer == Layer::Below);
    };
    return renderer->renderItem(paint.renderTarget, paint.viewport, item, paint.mask, paint.deviceRegion, paint.data, skipped, {});
}

}
