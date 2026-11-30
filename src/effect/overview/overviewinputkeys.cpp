#include "overview/overviewinput.h"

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

std::optional<Layout::Direction> arrowDirection(Qt::Key key)
{
    switch (key) {
    case Qt::Key_Left:
        return Layout::Direction::Left;
    case Qt::Key_Right:
        return Layout::Direction::Right;
    case Qt::Key_Up:
        return Layout::Direction::Up;
    case Qt::Key_Down:
        return Layout::Direction::Down;
    default:
        return std::nullopt;
    }
}

int zoomDirection(Qt::Key key)
{
    switch (key) {
    case Qt::Key_Plus:
    case Qt::Key_Equal:
        return 1;
    case Qt::Key_Minus:
    case Qt::Key_Underscore:
        return -1;
    default:
        return 0;
    }
}

}

bool OverviewInteraction::ownsKey(const KWin::KeyboardKeyEvent &event) const
{
    if (!m_hits.shown() || isModifierKey(event.key)) {
        return false;
    }
    KWin::EffectWindow *active = KWin::effects->activeWindow();
    const bool typingInOverlay = active && m_hits.isOverlay(active) && event.modifiersRelevantForGlobalShortcuts == Qt::NoModifier;
    return !typingInOverlay && !host().togglesOverview(event);
}

bool OverviewInteraction::isControlKey(const KWin::KeyboardKeyEvent &event) const
{
    KWin::EffectWindow *active = KWin::effects->activeWindow();
    if (active && m_hits.isOverlay(active)) {
        return false;
    }
    if (event.modifiersRelevantForGlobalShortcuts == Qt::NoModifier) {
        return true;
    }
    return event.modifiersRelevantForGlobalShortcuts == Qt::ShiftModifier && event.key == Qt::Key_Plus;
}

void OverviewInteraction::handleKey(Qt::Key key, bool repeat)
{
    if (const int direction = zoomDirection(key)) {
        zoomAroundSelection(direction);
        return;
    }
    if (const std::optional<Layout::Direction> direction = arrowDirection(key)) {
        moveSelection(*direction);
        return;
    }
    if (repeat) {
        return;
    }
    if (key == Qt::Key_Return || key == Qt::Key_Enter) {
        landOnSelection();
    } else if (key == Qt::Key_Escape) {
        escape();
    }
}

void OverviewInteraction::escape()
{
    if (m_press && m_press->mode == Mode::DragWindow) {
        endWindowDrag(true);
        m_press->mode = Mode::Dead;
        return;
    }
    if (m_press && m_press->mode == Mode::ReorderRow) {
        endReorder(true);
        m_press->mode = Mode::Dead;
        return;
    }
    if (m_press && m_press->mode == Mode::Pan) {
        endPan();
        m_press->mode = Mode::Dead;
    }
    m_controls.closeToReturn();
}

bool OverviewInteraction::key(KWin::KeyboardKeyEvent *event)
{
    const quint32 code = event->nativeScanCode;
    if (trackMeta(*event)) {
        return false;
    }
    if (event->state == KWin::KeyboardKeyState::Released) {
        return m_keys.remove(code) > 0;
    }
    if (event->state == KWin::KeyboardKeyState::Repeated) {
        const auto held = m_keys.constFind(code);
        if (held == m_keys.constEnd()) {
            return false;
        }
        if (*held && (arrowDirection(event->key) || zoomDirection(event->key) != 0)) {
            handleKey(event->key, true);
        }
        return true;
    }
    if (!ownsKey(*event)) {
        return false;
    }
    const bool control = isControlKey(*event);
    if (control) {
        handleKey(event->key, false);
    } else {
        hintKey(*event);
    }
    m_keys.insert(code, control);
    return true;
}

}
