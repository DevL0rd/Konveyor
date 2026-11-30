#pragma once

#include <input.h>

#include <QPointF>
#include <QSet>

namespace KWin
{
class Effect;
}

namespace Konveyor
{

class OverviewPointerSink
{
public:
    virtual ~OverviewPointerSink() = default;

    virtual bool pointerShown() const = 0;
    virtual bool pointerHeld() const = 0;
    virtual bool pointerTakes(const QPointF &position) const = 0;
    virtual void pointerMoved(const QPointF &position) = 0;
    virtual void pointerButton(const KWin::PointerButtonEvent &event) = 0;
};

class OverviewPointerFilter final : public KWin::InputEventFilter
{
public:
    OverviewPointerFilter(KWin::Effect &effect, OverviewPointerSink &sink);
    ~OverviewPointerFilter() override;

    bool pointerMotion(KWin::PointerMotionEvent *event) override;
    bool pointerButton(KWin::PointerButtonEvent *event) override;

    void release();

private:
    bool refresh(const QPointF &position);
    void setIntercepting(bool on);

    KWin::Effect &m_effect;
    OverviewPointerSink &m_sink;
    QSet<Qt::MouseButton> m_swallowed;
    bool m_intercepting = false;
};

}
