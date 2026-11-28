#pragma once

#include <input.h>

#include <QPointF>
#include <QSet>

#include <functional>

namespace Konveyor
{

class MinimapPointerFilter final : public KWin::InputEventFilter
{
public:
    MinimapPointerFilter(std::function<bool(const QPointF &)> covers, std::function<void(const QPointF &)> clicked);

    bool pointerButton(KWin::PointerButtonEvent *event) override;
    bool pointerMotion(KWin::PointerMotionEvent *event) override;

private:
    std::function<bool(const QPointF &)> m_covers;
    std::function<void(const QPointF &)> m_clicked;
    QSet<Qt::MouseButton> m_swallowed;
};

}
