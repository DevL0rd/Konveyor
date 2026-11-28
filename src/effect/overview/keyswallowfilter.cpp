#include "overview/keyswallowfilter.h"

#include <input_event.h>

namespace Konveyor
{

KeySwallowFilter::KeySwallowFilter(Wants wants)
    : KWin::InputEventFilter(KWin::InputFilterOrder::Effects)
    , m_wants(std::move(wants))
{
    KWin::input()->installInputEventFilter(this);
}

void KeySwallowFilter::reset()
{
    m_swallowed.clear();
}

bool KeySwallowFilter::keyboardKey(KWin::KeyboardKeyEvent *event)
{
    const quint32 code = event->nativeScanCode;
    switch (event->state) {
    case KWin::KeyboardKeyState::Released:
        return m_swallowed.remove(code);
    case KWin::KeyboardKeyState::Repeated:
        return m_swallowed.contains(code);
    case KWin::KeyboardKeyState::Pressed:
        if (!m_wants(*event)) {
            return false;
        }
        m_swallowed.insert(code);
        return true;
    }
    Q_UNREACHABLE();
}

}
