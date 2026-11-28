#include "overview/minimap.h"

#include "config/log.h"
#include "overview/zoomcontroller.h"

#include <core/output.h>
#include <effect/effecthandler.h>
#include <effect/effectwindow.h>
#include <scene/windowitem.h>
#include <window.h>

#include <algorithm>
#include <cmath>
#include <ranges>
#include <utility>

namespace Konveyor
{

namespace
{

constexpr double kHintBackgroundAlpha = 0.85;

bool onOutput(const KWin::EffectWindow *window, const QString &output)
{
    return window->screen() && window->screen()->name() == output;
}

bool paintsNow(KWin::EffectWindow *window)
{
    const KWin::WindowItem *item = window->window()->windowItem();
    return item && item->isVisible() && window->isOnCurrentDesktop() && window->isOnCurrentActivity() && !window->isMinimized();
}

bool otherFullScreenEffect(const KWin::Effect &self)
{
    const KWin::Effect *active = KWin::effects->activeFullScreenEffect();
    return active && active != &self;
}

}

StackMinimap::StackMinimap(OverviewHost &host, ZoomController &zoom)
    : Minimap(host)
    , m_zoom(zoom)
    , m_filter([this](const QPointF &position) { return covers(position); }, [this](const QPointF &position) { clicked(position); })
{
    QObject::connect(&m_accent, &AccentColor::changed, &m_accent, [this] {
        apply(this->host().config());
        if (!m_maps.isEmpty()) {
            KWin::effects->addRepaintFull();
        }
    });
    apply(host.config());
}

StackMinimap::~StackMinimap() = default;

void StackMinimap::apply(const Config::Config &config)
{
    m_look = Layout::zoomSettingsFrom(config).look;
    m_overviewZoom = config.overview.zoom;
    m_minimapLook.size = config.minimap.size;
    m_windows = config.minimap.windows;
    m_showHint = config.minimap.shortcutHint;
    m_enabled = config.minimap.enabled && config.overview.enabled;
    if (config.minimap.enabled && !config.overview.enabled && !std::exchange(m_reportedNoOverview, true)) {
        qCWarning(lcKonveyor) << "konveyor: the minimap needs overview on to expand into it, so it stays hidden";
    }
    if (m_enabled && !KWin::effects->isOpenGLCompositing() && !std::exchange(m_reportedNoOpenGL, true)) {
        qCWarning(lcKonveyor) << "konveyor: the minimap needs OpenGL compositing, so it stays hidden";
    }
    QColor background = m_accent.colorFor(Config::ColorSource::SystemWindow);
    background.setAlphaF(kHintBackgroundAlpha);
    m_hint.setLook({minimapHintText(config), m_accent.colorFor(Config::ColorSource::SystemWindowText), background});
}

bool StackMinimap::isActive() const
{
    return !m_maps.isEmpty() || !m_expand.isEmpty() || (m_held && canShow());
}

void StackMinimap::configChanged(const Config::Config &config)
{
    apply(config);
    if (!m_enabled) {
        m_expand.clear();
        hide();
    }
}

void StackMinimap::outputRemoved(const QString &name)
{
    m_maps.remove(name);
    m_expand.remove(name);
    m_reportedBare.remove(name);
}

void StackMinimap::screenLocked(bool locked)
{
    m_locked = locked;
    if (locked) {
        m_expand.clear();
        hide();
    }
}

void StackMinimap::teardown(bool compositorQuitting)
{
    Q_UNUSED(compositorQuitting)
    m_held = false;
    m_expand.clear();
    hide();
    m_holds.releaseAll();
    m_hooks.releaseAll();
    m_painter.release();
    m_hint.release();
}

void StackMinimap::setHeld(bool held)
{
    if (std::exchange(m_held, held) == held) {
        return;
    }
    if (held) {
        KWin::effects->addRepaintFull();
    } else if (m_expand.isEmpty()) {
        hide();
    }
}

bool StackMinimap::usable() const
{
    return m_enabled && !m_locked && KWin::effects->isOpenGLCompositing();
}

bool StackMinimap::canShow() const
{
    if (!usable() || otherFullScreenEffect(host().effect) || std::abs(m_zoom.model().state().u) > Layout::ZoomEpsilon) {
        return false;
    }
    const QList<Layout::WorkspaceStack> stacks = host().readEngine().workspaceStacks();
    return std::ranges::any_of(stacks, [this](const Layout::WorkspaceStack &stack) { return !outputBlocked(stack); });
}

bool StackMinimap::heldVisible() const
{
    return m_held && usable() && !otherFullScreenEffect(host().effect) && std::abs(m_zoom.model().state().u) <= Layout::ZoomEpsilon;
}

bool StackMinimap::outputBlocked(const Layout::WorkspaceStack &stack) const
{
    const QList<KWin::EffectWindow *> order = KWin::effects->stackingOrder();
    for (KWin::EffectWindow *window : order | std::views::reverse) {
        if (window->isManaged() && (window->isNormalWindow() || window->isDialog()) && window->isOnCurrentDesktop()
            && !window->isMinimized() && onOutput(window, stack.output)) {
            return window->isFullScreen();
        }
    }
    return false;
}

void StackMinimap::prePaintScreen(KWin::ScreenPrePaintData &data, Anim::Duration zoomTime)
{
    Q_UNUSED(zoomTime)
    rebuild();
    if (!m_maps.isEmpty()) {
        data.mask = static_cast<int>(static_cast<unsigned>(data.mask) | KWin::Effect::PAINT_SCREEN_WITH_TRANSFORMED_WINDOWS);
    }
}

void StackMinimap::rebuild()
{
    if (!m_expand.isEmpty() && expandOver()) {
        m_expand.clear();
        m_repaintAfter = true;
    }
    const bool held = heldVisible();
    if (!held && m_expand.isEmpty()) {
        m_repaintAfter = hide() || m_repaintAfter;
        return;
    }
    QHash<QString, Map> maps;
    for (const Layout::WorkspaceStack &stack : host().readEngine().workspaceStacks()) {
        std::optional<Map> map = m_expand.isEmpty() ? heldMap(stack) : expandMap(stack);
        if (map) {
            maps.insert(stack.output, std::move(*map));
        }
    }
    m_maps = std::move(maps);
    updateHolds();
}

KWin::EffectWindow *StackMinimap::topmostOn(const Layout::WorkspaceStack &stack)
{
    const QList<KWin::EffectWindow *> order = KWin::effects->stackingOrder();
    for (KWin::EffectWindow *window : order | std::views::reverse) {
        if (paintsNow(window) && QRectF(window->expandedGeometry()).intersects(stack.geometry)) {
            m_reportedBare.remove(stack.output);
            return window;
        }
    }
    if (!m_reportedBare.contains(stack.output)) {
        m_reportedBare.insert(stack.output);
        qCWarning(lcKonveyor) << "konveyor: the minimap has no window to paint after on" << stack.output << "so it is not shown there";
    }
    return nullptr;
}

void StackMinimap::updateHolds()
{
    if (m_windows != Config::MinimapWindows::Live) {
        m_holds.release(HoldOwner::Minimap);
        m_hooks.release(HoldOwner::Minimap);
        return;
    }
    QSet<KWin::EffectWindow *> held;
    QHash<KWin::EffectWindow *, QRectF> hooked;
    for (const Map &map : std::as_const(m_maps)) {
        const QRectF clip = Layout::morphRect(map.layout.content, map.stack.geometry, map.t);
        for (const Copy &copy : map.copies) {
            const QRectF painted
                = Layout::morphRect(copy.from, copy.to, map.t).intersected(cardRect(map, copy.row, map.t)).intersected(clip);
            if (painted.isEmpty()) {
                continue;
            }
            const bool hidden = !copy.window->isOnCurrentDesktop();
            if (hidden) {
                held.insert(copy.window);
            }
            if (hidden || !map.stack.geometry.contains(copy.window->expandedGeometry())) {
                hooked.insert(copy.window, painted);
            }
        }
    }
    m_holds.set(HoldOwner::Minimap, held);
    m_hooks.set(HoldOwner::Minimap, hooked);
}

bool StackMinimap::hide()
{
    if (m_maps.isEmpty() && m_holds.isEmpty() && m_hooks.isEmpty()) {
        return false;
    }
    m_maps.clear();
    m_holds.release(HoldOwner::Minimap);
    m_hooks.release(HoldOwner::Minimap);
    KWin::effects->addRepaintFull();
    return true;
}

void StackMinimap::postPaintScreen()
{
    if (std::exchange(m_repaintAfter, false)) {
        KWin::effects->addRepaintFull();
    }
}

}
