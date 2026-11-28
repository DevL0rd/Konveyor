#include "overview/minimappointerfilter.h"

#include <input_event.h>

#include <utility>

namespace Konveyor
{

MinimapPointerFilter::MinimapPointerFilter(std::function<bool(const QPointF &)> covers, std::function<void(const QPointF &)> clicked)
    : KWin::InputEventFilter(KWin::InputFilterOrder::TabBox)
    , m_covers(std::move(covers))
    , m_clicked(std::move(clicked))
{
    KWin::input()->installInputEventFilter(this);
}

bool MinimapPointerFilter::pointerButton(KWin::PointerButtonEvent *event)
{
    if (event->state == KWin::PointerButtonState::Released) {
        return m_swallowed.remove(event->button);
    }
    if (!m_covers(event->position)) {
        return false;
    }
    m_swallowed.insert(event->button);
    if (event->button == Qt::LeftButton) {
        m_clicked(event->position);
    }
    return true;
}

bool MinimapPointerFilter::pointerMotion(KWin::PointerMotionEvent *event)
{
    Qt::MouseButtons foreign = event->buttons;
    for (const Qt::MouseButton button : std::as_const(m_swallowed)) {
        foreign &= ~button;
    }
    return foreign == Qt::NoButton && m_covers(event->position);
}

}
