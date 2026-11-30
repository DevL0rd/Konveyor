#include "overview/overviewpointerfilter.h"

#include <effect/effecthandler.h>
#include <input_event.h>

namespace Konveyor
{

OverviewPointerFilter::OverviewPointerFilter(KWin::Effect &effect, OverviewPointerSink &sink)
    : KWin::InputEventFilter(KWin::InputFilterOrder::TabBox)
    , m_effect(effect)
    , m_sink(sink)
{
    KWin::input()->installInputEventFilter(this);
}

OverviewPointerFilter::~OverviewPointerFilter()
{
    release();
}

void OverviewPointerFilter::release()
{
    setIntercepting(false);
}

void OverviewPointerFilter::setIntercepting(bool on)
{
    if (on == m_intercepting) {
        return;
    }
    m_intercepting = on;
    if (on) {
        KWin::effects->startMouseInterception(&m_effect, Qt::ArrowCursor);
    } else {
        KWin::effects->stopMouseInterception(&m_effect);
    }
}

bool OverviewPointerFilter::refresh(const QPointF &position)
{
    if (!m_sink.pointerShown()) {
        release();
        return false;
    }
    const bool takes = m_sink.pointerHeld() || m_sink.pointerTakes(position);
    setIntercepting(takes);
    return takes;
}

bool OverviewPointerFilter::pointerMotion(KWin::PointerMotionEvent *event)
{
    if (refresh(event->position)) {
        m_sink.pointerMoved(event->position);
    }
    return false;
}

bool OverviewPointerFilter::pointerButton(KWin::PointerButtonEvent *event)
{
    if (event->state == KWin::PointerButtonState::Released && m_swallowed.remove(event->button)) {
        return true;
    }
    if (!refresh(event->position)) {
        if (m_sink.pointerShown() && event->state == KWin::PointerButtonState::Pressed
            && event->modifiersRelevantForShortcuts != Qt::NoModifier) {
            m_swallowed.insert(event->button);
            return true;
        }
        return false;
    }
    m_sink.pointerButton(*event);
    return true;
}

}
