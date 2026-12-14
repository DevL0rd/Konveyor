#include "overview/minimap.h"

#include "config/loader.h"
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

bool otherFullScreenEffect(const KWin::Effect &self)
{
    const KWin::Effect *active = KWin::effects->activeFullScreenEffect();
    return active && active != &self;
}

bool opensOverview(const Config::Bind &bind)
{
    return bind.trigger == Config::BindTrigger::Key
        && (bind.action.name == QLatin1String("toggle-overview") || bind.action.name == QLatin1String("open-overview"));
}

QString hintText(const Config::Config &config)
{
    const auto bind = std::ranges::find_if(config.binds, opensOverview);
    if (bind == config.binds.cend()) {
        return QStringLiteral("Click for overview");
    }
    return QStringLiteral("%1  Overview").arg(Config::bindKeyLabel(*bind));
}

bool paintsNow(KWin::EffectWindow *window)
{
    const KWin::WindowItem *item = window->window()->windowItem();
    return item && item->isVisible() && window->isOnCurrentDesktop() && window->isOnCurrentActivity() && !window->isMinimized();
}

}

StackMinimap::StackMinimap(OverviewHost &host, ZoomController &zoom)
    : OverviewPart(host)
    , m_zoom(zoom)
    , m_filter([this](const QPointF &position) { return covers(position); }, [this](const QPointF &position) { clicked(position); })
{
    QObject::connect(&m_accent, &AccentColor::changed, &m_accent, [this] {
        apply(this->host().config());
        if (m_map) {
            KWin::effects->addRepaintFull();
        }
    });
    apply(host.config());
}

StackMinimap::~StackMinimap() = default;

void StackMinimap::apply(const Config::Config &config)
{
    m_cardBroken = false;
    m_look.size = config.minimap.size;
    m_look.maxWidth = config.minimap.maxWidth;
    m_look.workspaces = config.minimap.workspaces;
    m_windows = config.minimap.windows;
    m_dim = config.overview.backdropDim;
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
    const QString text = hintText(config);
    if (text != m_hintText) {
        m_hintText = text;
        qCInfo(lcKonveyor) << "konveyor: the minimap hint reads" << text;
    }
    m_hint.setLook({text, m_accent.colorFor(Config::ColorSource::SystemWindowText), background});
}

bool StackMinimap::isActive() const
{
    return m_map.has_value() || m_expand.has_value() || (m_held && canShow());
}

void StackMinimap::configChanged(const Config::Config &config)
{
    apply(config);
    if (!m_enabled) {
        m_expand.reset();
        hide();
    }
}

void StackMinimap::outputRemoved(const QString &name)
{
    m_reportedNoDesktop.remove(name);
    if ((m_map && m_map->layout.output == name) || (m_expand && m_expand->output == name)) {
        m_expand.reset();
        hide();
    }
}

void StackMinimap::screenLocked(bool locked)
{
    m_locked = locked;
    if (locked) {
        m_expand.reset();
        hide();
    }
}

void StackMinimap::teardown(bool compositorQuitting)
{
    Q_UNUSED(compositorQuitting)
    m_held = false;
    m_expand.reset();
    hide();
    m_holds.releaseAll();
    m_hooks.releaseAll();
    m_painter.release();
    m_hint.release();
    m_art.release();
}

void StackMinimap::setHeld(bool held)
{
    if (std::exchange(m_held, held) == held) {
        return;
    }
    if (held) {
        KWin::effects->addRepaintFull();
    } else if (!m_expand) {
        hide();
    }
}

bool StackMinimap::usable() const
{
    return m_enabled && !m_locked && KWin::effects->isOpenGLCompositing();
}

bool StackMinimap::shownNow() const
{
    return usable() && !otherFullScreenEffect(host().effect) && std::abs(m_zoom.model().state().u) <= Layout::ZoomEpsilon;
}

bool StackMinimap::canShow() const
{
    if (!shownNow()) {
        return false;
    }
    const std::optional<Layout::WorkspaceStack> stack = hostStack(host().readEngine().workspaceStacks());
    return stack && !outputBlocked(*stack);
}

std::optional<QString> StackMinimap::focusOutput() const
{
    return host().readEngine().focusedOutput();
}

std::optional<Layout::WorkspaceStack> StackMinimap::hostStack(const QList<Layout::WorkspaceStack> &stacks) const
{
    const std::optional<QString> output = focusOutput();
    if (!output) {
        return std::nullopt;
    }
    const auto found = std::ranges::find(stacks, *output, &Layout::WorkspaceStack::output);
    if (found == stacks.cend() || found->workspaces.isEmpty()) {
        return std::nullopt;
    }
    return *found;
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
    Q_UNUSED(data)
    Q_UNUSED(zoomTime)
    rebuild();
}

void StackMinimap::rebuild()
{
    if (m_expand && expandOver()) {
        m_expand.reset();
        m_repaintAfter = true;
    }
    if (!m_expand && !(m_held && shownNow())) {
        m_repaintAfter = hide() || m_repaintAfter;
        return;
    }
    const QList<Layout::WorkspaceStack> stacks = host().readEngine().workspaceStacks();
    replace(m_expand ? expandMap(stacks) : heldMap(stacks));
    updateHolds();
}

void StackMinimap::replace(std::optional<Map> map)
{
    const bool same = m_map && map && m_map->layout.rect == map->layout.rect && m_map->copies == map->copies && m_map->t == map->t
        && m_map->focus == map->focus && m_map->keys == map->keys && m_map->reach == map->reach;
    if (!same) {
        QRectF dirty;
        if (m_map) {
            dirty = m_map->bounds;
        }
        if (map) {
            dirty = dirty.united(map->bounds);
        }
        if (!dirty.isEmpty()) {
            KWin::effects->addRepaint(KWin::RectF(dirty));
        }
    }
    m_map = std::move(map);
}

void StackMinimap::updateHolds()
{
    if (!m_map) {
        m_holds.release(HoldOwner::Minimap);
        m_hooks.release(HoldOwner::Minimap);
        return;
    }
    QSet<KWin::EffectWindow *> held;
    QHash<KWin::EffectWindow *, QRectF> hooked;
    const QRectF clip = Layout::morphRect(m_map->layout.rect, m_map->workArea, Layout::morphProgress(m_map->t));
    for (const Copy &copy : std::as_const(m_map->copies)) {
        if (!copy.window) {
            continue;
        }
        const QRectF painted = Layout::morphRect(copy.from, copy.to, Layout::morphProgress(m_map->t)).intersected(clip);
        if (painted.isEmpty()) {
            continue;
        }
        if (m_windows == Config::MinimapWindows::Live && !paintsNow(copy.window)) {
            held.insert(copy.window);
        }
        if (m_windows == Config::MinimapWindows::Live) {
            hooked.insert(copy.window, painted);
        }
    }
    m_holds.set(HoldOwner::Minimap, held);
    m_hooks.set(HoldOwner::Minimap, hooked);
}

bool StackMinimap::hide()
{
    if (!m_map && m_holds.isEmpty() && m_hooks.isEmpty()) {
        return false;
    }
    m_map.reset();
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
