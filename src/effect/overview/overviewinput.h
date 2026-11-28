#pragma once

#include "layout/overview/zoommodel.h"
#include "overview/keyswallowfilter.h"
#include "overview/overviewhit.h"
#include "overview/overviewpointerfilter.h"
#include "overview/overviewsystem.h"

#include <effect/effectwindow.h>

#include <QPointF>
#include <QPointer>
#include <QSet>

#include <functional>
#include <optional>

namespace Konveyor
{

struct OverviewControls
{
    std::function<void(const Layout::ReturnWorkspace &, std::optional<Layout::WindowId>)> zoomInto;
    std::function<void()> closeToReturn;
};

struct ReorderPreview
{
    QString output;
    int from = 0;
    int to = 0;
};

class OverviewInteraction final : public OverviewInput, private OverviewPointerSink
{
public:
    OverviewInteraction(OverviewHost &host, const Layout::ZoomModel &zoom, OverviewControls controls);
    ~OverviewInteraction() override;

    void configChanged(const Config::Config &config) override;
    void flushed() override;
    void windowRemoved(Layout::WindowId id) override;
    void outputRemoved(const QString &name) override;
    void screenLocked(bool locked) override;
    void teardown(bool compositorQuitting) override;

    bool key(KWin::KeyboardKeyEvent *event) override;
    bool touchDown(qint32 id, const QPointF &position, qint64 timestampMs) override;
    bool touchMotion(qint32 id, const QPointF &position, qint64 timestampMs) override;
    bool touchUp(qint32 id, qint64 timestampMs) override;
    void touchCancel() override;

    std::optional<ReorderPreview> reorder() const;

private:
    enum class Mode
    {
        Pending,
        DragWindow,
        Reorder,
        Dead
    };

    enum class Axis
    {
        Horizontal,
        Vertical
    };

    struct Press
    {
        OverviewHit hit;
        QPointF start;
        Mode mode = Mode::Pending;
        int target = 0;
        QPointer<KWin::EffectWindow> lifted;
    };

    struct Swipe
    {
        double perInput = 1;
    };

    struct Touch
    {
        qint32 id = 0;
        QPointF start;
        QPointF last;
        OverviewHit hit;
        std::optional<Axis> axis;
    };

    bool pointerShown() const override { return m_hits.shown(); }
    bool pointerHeld() const override { return m_press.has_value(); }
    bool pointerTakes(const QPointF &position) const override { return !m_hits.isOverlayAt(position); }
    void pointerMoved(const QPointF &position) override;
    void pointerButton(const KWin::PointerButtonEvent &event) override;
    bool pointerAxis(const KWin::PointerAxisEvent &event) override;

    void leave();
    bool swallowsKey(const KWin::KeyboardKeyEvent &event) const;
    bool handleKey(Qt::Key key, bool repeat);
    void run(const char *name);
    void zoomIntoFocus();
    void click(const OverviewHit &hit);

    void press(const QPointF &position);
    void release();
    void moveBeyondThreshold(const QPointF &position);
    void beginWindowDrag(const QPointF &position);
    void dragWindowTo(const QPointF &position);
    void endWindowDrag(bool cancel);
    void commitReorder();

    bool wheelStep(const KWin::PointerAxisEvent &event);
    bool fingerPan(const KWin::PointerAxisEvent &event);
    void step(Axis axis, int direction);
    void activateCard(const StackPick &pick, int row);
    void beginSwipe(Axis axis, const StackPick &pick, int row, double scale);
    double swipeScale(Axis axis, const StackPick &pick) const;
    void feedSwipe(Axis axis, double delta, qint64 timestampMs);
    void endSwipe(Axis axis);
    void endSwipes();

    void touchPanTo(Touch &touch, const QPointF &position, qint64 timestampMs);
    void dropTouch();

    OverviewControls m_controls;
    OverviewHits m_hits;
    OverviewPointerFilter m_pointer;
    KeySwallowFilter m_swallow;
    std::optional<Press> m_press;
    std::optional<Swipe> m_swipes[2];
    QSet<quint32> m_keys;
    QSet<qint32> m_touches;
    std::optional<Touch> m_touch;
    double m_wheel[2] = {0, 0};
    bool m_enabled = false;
};

}
