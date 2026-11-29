#pragma once

#include "layout/overview/zoommodel.h"
#include "overview/keyswallowfilter.h"
#include "overview/overviewhit.h"
#include "overview/overviewpointerfilter.h"
#include "overview/overviewsystem.h"

#include <effect/effectwindow.h>

#include <QHash>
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
    std::function<void(const QString &, const QPointF &)> pan;
    std::function<void()> releasePan;
    std::function<void(const QString &, const QPointF &)> follow;
    std::function<void(int, const Layout::ZoomFocus &)> zoomStep;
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

    void prePaintScreen() override;
    void select(Layout::WindowId id) override;
    std::optional<Layout::WindowId> selection() const override { return m_selected; }
    std::optional<RowReorder> reorder() const override { return m_reorder; }

    bool key(KWin::KeyboardKeyEvent *event) override;
    bool touchDown(qint32 id, const QPointF &position, qint64 timestampMs) override;
    bool touchMotion(qint32 id, const QPointF &position, qint64 timestampMs) override;
    bool touchUp(qint32 id, qint64 timestampMs) override;
    void touchCancel() override;

private:
    enum class Mode
    {
        Pending,
        DragWindow,
        ReorderRow,
        Pan,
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
        QPointF last;
        Mode mode = Mode::Pending;
        QPointer<KWin::EffectWindow> lifted;
    };

    struct Touch
    {
        qint32 id = 0;
        QPointF start;
        QPointF last;
        OverviewHit hit;
        bool panning = false;
    };

    struct Follow
    {
        QString output;
        QPointF camera;
    };

    bool pointerShown() const override { return m_hits.shown(); }
    bool pointerHeld() const override { return m_press.has_value(); }
    bool pointerTakes(const QPointF &position) const override { return !m_hits.isOverlayAt(position); }
    void pointerMoved(const QPointF &position) override;
    void pointerButton(const KWin::PointerButtonEvent &event) override;
    bool pointerAxis(const KWin::PointerAxisEvent &event) override;

    void leave();
    void resetSelection();
    void setSelection(std::optional<Layout::WindowId> id);
    bool swallowsKey(const KWin::KeyboardKeyEvent &event) const;
    bool takesKey(const KWin::KeyboardKeyEvent &event) const;
    bool handleKey(Qt::Key key, bool repeat);
    void escape();
    void moveSelection(Layout::Direction direction);
    void zoomAroundSelection(int direction);
    void landOnSelection();
    void click(const OverviewHit &hit);
    void hover(const QPointF &position);

    void press(const QPointF &position);
    void release();
    void moveBeyondThreshold(const QPointF &position);
    void beginWindowDrag(const QPointF &position);
    void dragWindowTo(const QPointF &position);
    void endWindowDrag(bool cancel);
    void beginReorder(const QPointF &position);
    void reorderTo(const QPointF &position);
    void endReorder(bool cancel);
    void beginPan(const QPointF &position);
    void panTo(const QPointF &position);
    void endPan();

    bool wheelPan(const KWin::PointerAxisEvent &event);
    bool fingerPan(const KWin::PointerAxisEvent &event);
    QPointF baseCamera(const CanvasPick &pick) const;
    void followTo(const QString &output, const QPointF &camera);
    void panByChevron(const OverviewHit &hit);
    double revealMargin() const;

    void touchPanTo(Touch &touch, const QPointF &position);
    void dropTouch();

    const Layout::ZoomModel &m_zoom;
    OverviewControls m_controls;
    OverviewHits m_hits;
    OverviewPointerFilter m_pointer;
    KeySwallowFilter m_swallow;
    std::optional<Press> m_press;
    std::optional<Layout::WindowId> m_selected;
    std::optional<RowReorder> m_reorder;
    std::optional<Follow> m_follow;
    QSet<quint32> m_keys;
    QSet<qint32> m_touches;
    std::optional<Touch> m_touch;
    bool m_enabled = false;
    bool m_wasShown = false;
    bool m_fingerPanning = false;
};

}
