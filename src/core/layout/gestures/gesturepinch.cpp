#include "layout/gestures/gesturerouter.h"

#include "config/log.h"

#include <utility>

namespace Konveyor::Layout
{

void GestureRouter::setZoomSink(ZoomSink *sink)
{
    m_zoom = sink;
}

bool GestureRouter::takesTouchpadSwipe(int fingers) const
{
    const Allowed allowed = allowedFor(m_config.touchpad, fingers);
    return allowed.swipe || allowed.windowSwipe;
}

bool GestureRouter::zoomAvailable()
{
    if (!m_zoom && !std::exchange(m_warnedNoZoom, true)) {
        qCWarning(lcKonveyor) << "konveyor: a pinch is set to zoom but no zoom controller is installed, so pinches are not taken";
    }
    return m_zoom && m_zoom->zoomEnabled();
}

void GestureRouter::beginPinch(Swipe &gesture, std::optional<QPointF> focus)
{
    gesture.axis = Axis::Pinch;
    gesture.pinchBase = gesture.device == GestureDevice::Touchscreen ? spread() : 1.0;
    gesture.pinchCarry = 1.0;
    gesture.pinchScale = 1.0;
    m_zoom->zoomBegin(gesture.device, gesture.output, focus);
}

void GestureRouter::feedPinch(Swipe &gesture, double scale, std::optional<QPointF> focus)
{
    if (!m_zoom) {
        return;
    }
    gesture.pinchScale = gesture.pinchCarry * scale / gesture.pinchBase;
    m_zoom->zoomUpdate(gesture.pinchScale, focus);
}

void GestureRouter::feedTouchPinch()
{
    if (m_touch.pinchBase > 0.0) {
        feedPinch(m_touch, spread(), centroid());
    }
}

}
