#include "overview/overviewinput.h"

#include "config/log.h"

#include <effect/effecthandler.h>
#include <effect/effectwindow.h>
#include <input_event.h>

#include <QSet>

namespace Konveyor
{

namespace
{

bool isModifierKey(Qt::Key key)
{
    static const QSet<Qt::Key> modifiers {Qt::Key_Shift, Qt::Key_Control, Qt::Key_Alt, Qt::Key_AltGr, Qt::Key_Meta, Qt::Key_Super_L,
        Qt::Key_Super_R, Qt::Key_Hyper_L, Qt::Key_Hyper_R, Qt::Key_CapsLock, Qt::Key_NumLock, Qt::Key_ScrollLock, Qt::Key_Mode_switch};
    return modifiers.contains(key);
}

bool isArrow(Qt::Key key)
{
    return key == Qt::Key_Left || key == Qt::Key_Right || key == Qt::Key_Up || key == Qt::Key_Down;
}

}

OverviewInteraction::OverviewInteraction(OverviewHost &host, const Layout::ZoomModel &zoom, OverviewControls controls)
    : OverviewInput(host)
    , m_controls(std::move(controls))
    , m_hits(host, zoom)
    , m_pointer(host.effect, *this)
    , m_swallow([this](const KWin::KeyboardKeyEvent &event) { return swallowsKey(event); })
{ }

OverviewInteraction::~OverviewInteraction() = default;

void OverviewInteraction::configChanged(const Config::Config &config)
{
    m_hits.configChanged(config);
    m_enabled = config.overview.enabled;
    if (!m_enabled) {
        leave();
    }
}

void OverviewInteraction::flushed()
{
    if (!m_hits.shown()) {
        leave();
    }
}

void OverviewInteraction::windowRemoved(Layout::WindowId id)
{
    if (m_press && m_press->mode == Mode::DragWindow && m_press->hit.window == id) {
        endWindowDrag(true);
        m_press->mode = Mode::Dead;
    }
}

void OverviewInteraction::outputRemoved(const QString &name)
{
    if (m_press && m_press->hit.output == name) {
        leave();
    }
}

void OverviewInteraction::screenLocked(bool locked)
{
    if (locked) {
        leave();
        m_swallow.reset();
        m_keys.clear();
    }
}

void OverviewInteraction::teardown(bool compositorQuitting)
{
    Q_UNUSED(compositorQuitting)
    leave();
    m_swallow.reset();
    m_keys.clear();
}

void OverviewInteraction::leave()
{
    if (m_press && m_press->mode == Mode::DragWindow) {
        endWindowDrag(true);
    }
    m_press.reset();
    dropTouch();
    m_touches.clear();
    endSwipes();
    m_wheel[0] = m_wheel[1] = 0;
    m_pointer.release();
}

std::optional<ReorderPreview> OverviewInteraction::reorder() const
{
    if (!m_press || m_press->mode != Mode::Reorder) {
        return std::nullopt;
    }
    return ReorderPreview {m_press->hit.output, m_press->hit.row, m_press->target};
}

bool OverviewInteraction::swallowsKey(const KWin::KeyboardKeyEvent &event) const
{
    if (!m_hits.shown() || isModifierKey(event.key)) {
        return false;
    }
    KWin::EffectWindow *active = KWin::effects->activeWindow();
    return !active || !m_hits.isOverlay(active);
}

void OverviewInteraction::run(const char *name)
{
    const Config::Action action {QString::fromLatin1(name), {}, {}};
    const Layout::ActionResult result = host().changeEngine().perform(action);
    if (!result.ok) {
        qCWarning(lcKonveyor) << "konveyor: overview action" << name << "failed:" << result.error;
    }
}

bool OverviewInteraction::handleKey(Qt::Key key, bool repeat)
{
    switch (key) {
    case Qt::Key_Left:
        run("focus-column-left");
        return true;
    case Qt::Key_Right:
        run("focus-column-right");
        return true;
    case Qt::Key_Up:
        run("focus-window-or-workspace-up");
        return true;
    case Qt::Key_Down:
        run("focus-window-or-workspace-down");
        return true;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (!repeat) {
            zoomIntoFocus();
        }
        return true;
    case Qt::Key_Escape:
        if (!repeat) {
            if (m_press && m_press->mode == Mode::DragWindow) {
                endWindowDrag(true);
                m_press->mode = Mode::Dead;
            } else if (m_press && m_press->mode == Mode::Reorder) {
                m_press->mode = Mode::Dead;
            } else {
                m_controls.closeToReturn();
            }
        }
        return true;
    default:
        return false;
    }
}

bool OverviewInteraction::key(KWin::KeyboardKeyEvent *event)
{
    const quint32 code = event->nativeScanCode;
    if (event->state == KWin::KeyboardKeyState::Released) {
        return m_keys.remove(code);
    }
    const bool repeat = event->state == KWin::KeyboardKeyState::Repeated;
    if (repeat && m_keys.contains(code)) {
        return isArrow(event->key) ? handleKey(event->key, true) : true;
    }
    if (repeat || !swallowsKey(*event) || event->modifiersRelevantForGlobalShortcuts != Qt::NoModifier) {
        return false;
    }
    if (!handleKey(event->key, false)) {
        return false;
    }
    m_keys.insert(code);
    return true;
}

void OverviewInteraction::zoomIntoFocus()
{
    const std::optional<Layout::WindowId> focused = host().readEngine().focusedWindow();
    if (!focused) {
        m_controls.closeToReturn();
        return;
    }
    for (const Layout::WorkspaceStack &stack : host().readEngine().workspaceStacks()) {
        for (int row = 0; row < stack.workspaces.size(); ++row) {
            if (stack.workspaces.at(row).windows.contains(*focused)) {
                m_controls.zoomInto({stack.output, row}, std::nullopt);
                return;
            }
        }
    }
    qCWarning(lcKonveyor) << "konveyor: the focused window" << *focused
                          << "is on no workspace, so the overview closes to its return target";
    m_controls.closeToReturn();
}

void OverviewInteraction::click(const OverviewHit &hit)
{
    switch (hit.kind) {
    case HitKind::Window:
        m_controls.zoomInto({hit.output, hit.row}, hit.window);
        break;
    case HitKind::Card:
        m_controls.zoomInto({hit.output, hit.row}, std::nullopt);
        break;
    case HitKind::Backdrop:
        m_controls.closeToReturn();
        break;
    case HitKind::Overlay:
        break;
    }
}

}
