#include "input/gesturefilter.h"

#include <core/inputdevice.h>
#include <input_event.h>
#include <touch_input.h>

namespace Konveyor
{

namespace
{

qint64 millisecondsOf(std::chrono::microseconds time)
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(time).count();
}

}

GestureFilter::GestureFilter(GestureHandlers handlers)
    : KWin::InputEventFilter(KWin::InputFilterOrder::TabBox)
    , m_handlers(std::move(handlers))
{
    KWin::input()->installInputEventFilter(this);
}

GestureFilter::~GestureFilter() = default;

void GestureFilter::setObserver(GestureObserver *observer)
{
    m_observer = observer;
}

bool GestureFilter::swipeGestureBegin(KWin::PointerSwipeGestureBeginEvent *event)
{
    return (m_observer && m_observer->swipeBegin(event->fingerCount)) || m_handlers.swipeBegin(event->fingerCount);
}

bool GestureFilter::swipeGestureUpdate(KWin::PointerSwipeGestureUpdateEvent *event)
{
    const qint64 timestamp = millisecondsOf(event->time);
    return (m_observer && m_observer->swipeUpdate(event->delta, timestamp)) || m_handlers.swipeUpdate(event->delta, timestamp);
}

bool GestureFilter::swipeGestureEnd(KWin::PointerSwipeGestureEndEvent *event)
{
    Q_UNUSED(event)
    return (m_observer && m_observer->swipeEnd()) || m_handlers.swipeEnd();
}

bool GestureFilter::swipeGestureCancelled(KWin::PointerSwipeGestureCancelEvent *event)
{
    Q_UNUSED(event)
    return (m_observer && m_observer->swipeEnd()) || m_handlers.swipeEnd();
}

bool GestureFilter::pinchGestureBegin(KWin::PointerPinchGestureBeginEvent *event)
{
    return (m_observer && m_observer->pinchBegin(event->fingerCount)) || m_handlers.pinchBegin(event->fingerCount);
}

bool GestureFilter::pinchGestureUpdate(KWin::PointerPinchGestureUpdateEvent *event)
{
    return (m_observer && m_observer->pinchUpdate(event->scale)) || m_handlers.pinchUpdate(event->scale);
}

bool GestureFilter::pinchGestureEnd(KWin::PointerPinchGestureEndEvent *event)
{
    Q_UNUSED(event)
    return (m_observer && m_observer->pinchEnd()) || m_handlers.pinchEnd();
}

bool GestureFilter::pinchGestureCancelled(KWin::PointerPinchGestureCancelEvent *event)
{
    Q_UNUSED(event)
    return (m_observer && m_observer->pinchEnd()) || m_handlers.pinchEnd();
}

bool GestureFilter::touchDown(KWin::TouchDownEvent *event)
{
    if (KWin::input()->touch()->touchPointCount() == 1) {
        m_touchGestureTaken = false;
        m_handlers.touchSequenceStarted();
    }
    if (KWin::input()->touch()->touchPointCount() == 2 && m_handlers.multiTouchChanged) {
        m_handlers.multiTouchChanged(true);
    }
    const qint64 timestamp = millisecondsOf(event->time);
    const bool consumed
        = (m_observer && m_observer->touchDown(event->id, event->pos, timestamp)) || m_handlers.touchDown(event->id, event->pos, timestamp);
    if (consumed && !m_touchGestureTaken) {
        m_touchGestureTaken = true;
        m_syntheticCancel = true;
        KWin::input()->processFilters(&KWin::InputEventFilter::touchCancel);
        m_syntheticCancel = false;
    }
    return consumed;
}

bool GestureFilter::touchMotion(KWin::TouchMotionEvent *event)
{
    const qint64 timestamp = millisecondsOf(event->time);
    return (m_observer && m_observer->touchMotion(event->id, event->pos, timestamp))
        || m_handlers.touchMotion(event->id, event->pos, timestamp);
}

bool GestureFilter::touchUp(KWin::TouchUpEvent *event)
{
    const qint64 timestamp = millisecondsOf(event->time);
    const bool consumed = (m_observer && m_observer->touchUp(event->id, timestamp)) || m_handlers.touchUp(event->id, timestamp);
    if (KWin::input()->touch()->touchPointCount() == 0) {
        m_touchGestureTaken = false;
        if (m_handlers.multiTouchChanged) {
            m_handlers.multiTouchChanged(false);
        }
    }
    return consumed;
}

bool GestureFilter::touchCancel()
{
    if (m_syntheticCancel) {
        return false;
    }
    m_touchGestureTaken = false;
    if (m_observer) {
        m_observer->touchCancel();
    }
    m_handlers.touchCancel();
    if (m_handlers.multiTouchChanged) {
        m_handlers.multiTouchChanged(false);
    }
    return false;
}

bool GestureFilter::pointerAxis(KWin::PointerAxisEvent *event)
{
    return m_observer && m_observer->axis(event);
}

bool GestureFilter::pointerButton(KWin::PointerButtonEvent *event)
{
    if (!event->device || !event->device->isTouchpad()) {
        return false;
    }
    const Qt::MouseButton tapButton = event->device->property("lmrTapButtonMap").toBool() ? Qt::RightButton : Qt::MiddleButton;
    if (event->button != tapButton) {
        return false;
    }
    if (event->state == KWin::PointerButtonState::Pressed) {
        m_tapButtonTaken = m_handlers.takesTouchpadTapButton();
        return m_tapButtonTaken;
    }
    return std::exchange(m_tapButtonTaken, false);
}

}
