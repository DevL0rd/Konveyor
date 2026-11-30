#pragma once

#include "config/types.h"
#include "input/heldmodifiers.h"

#include <input.h>

#include <QSet>

#include <functional>

namespace Konveyor
{

Config::BindModifiers bindModifiersOf(Qt::KeyboardModifiers modifiers);

using PointerBind = std::function<bool(Config::BindTrigger, Config::BindModifiers, Config::MouseButton, Config::ScrollDirection)>;

struct InputHandlers
{
    PointerBind pointerBind;
    std::function<void(const QPointF &, qint64)> pointerMoved;
    std::function<void()> pointerReleased;
    std::function<bool(const QPointF &)> tabClicked;
    std::function<bool(quint32, Config::BindModifiers, bool)> keyPositionBind;
    std::function<void()> escapePressed;
    std::function<bool()> toggleDragFloating;
    std::function<void(bool, bool)> modifiersHeld;
    std::function<bool(int, bool, Qt::KeyboardModifiers)> peekKey;
    std::function<bool(bool)> peekPointer;
};

using OverviewKeyHandler = std::function<bool(KWin::KeyboardKeyEvent *)>;

class InputFilter : public KWin::InputEventFilter
{
public:
    explicit InputFilter(InputHandlers handlers);
    ~InputFilter() override;

    void setOverviewKeys(OverviewKeyHandler handler);

    bool pointerButton(KWin::PointerButtonEvent *event) override;
    bool pointerMotion(KWin::PointerMotionEvent *event) override;
    bool pointerAxis(KWin::PointerAxisEvent *event) override;
    bool keyboardKey(KWin::KeyboardKeyEvent *event) override;

private:
    bool triggersBind(const KWin::KeyboardKeyEvent *event);
    bool overviewTakesKey(KWin::KeyboardKeyEvent *event);

    InputHandlers m_handlers;
    OverviewKeyHandler m_overviewKeys;
    QSet<quint32> m_swallowedKeys;
    QSet<Qt::MouseButton> m_swallowedButtons;
    HeldModifiers m_modifiers;
    QMetaObject::Connection m_lockWatch;
};

class AxisFilter : public KWin::InputEventFilter
{
public:
    explicit AxisFilter(PointerBind pointerBind);

    bool pointerAxis(KWin::PointerAxisEvent *event) override;

private:
    PointerBind m_pointerBind;
};

class DragMotionFilter : public KWin::InputEventFilter
{
public:
    explicit DragMotionFilter(std::function<void(const QPointF &, qint64)> moved);

    bool pointerMotion(KWin::PointerMotionEvent *event) override;

private:
    std::function<void(const QPointF &, qint64)> m_moved;
};

}
