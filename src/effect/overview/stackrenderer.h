#pragma once

#include "decorations/accentcolor.h"
#include "layout/overview/stackgeometry.h"
#include "layout/overview/zoommodel.h"
#include "overview/damagehooks.h"
#include "overview/overviewpainter.h"
#include "overview/overviewsystem.h"
#include "overview/visibilityholds.h"
#include "overview/zoomtrace.h"

#include <QHash>
#include <QPointF>
#include <QRectF>
#include <QString>

#include <optional>

namespace Konveyor
{

class StackRenderer final : public Renderer
{
public:
    StackRenderer(OverviewHost &host, const Layout::ZoomModel &zoom);
    ~StackRenderer() override;

    bool isActive() const override { return m_engaged; }
    void configChanged(const Config::Config &config) override;
    void screenLocked(bool locked) override;
    void teardown(bool compositorQuitting) override;

    void prePaintScreen(KWin::ScreenPrePaintData &data, Anim::Duration zoomTime) override;
    void prePaintWindow(KWin::RenderView *view, KWin::EffectWindow *window, KWin::WindowPrePaintData &data) override;
    bool placeWindow(WindowPaint &paint) override;
    VisibilityHolds *holds() override { return &m_holds; }
    QString setTrace(bool on) override;
    QJsonDocument trace() const override;
    bool tracing() const override { return m_trace.isRecording(); }
    void addFrameCpu(std::chrono::nanoseconds cpu) override { m_trace.addCpu(cpu); }

private:
    struct Placement
    {
        QString output;
        QPointF anchor;
        double zoom = 1;
        QRectF painted;
        QRectF clip;
        bool visible = false;
    };

    struct Pass
    {
        Layout::WorkspaceStack stack;
        Layout::StackResult result;
        double t = 0;
    };

    void rebuild();
    void addPass(const Layout::WorkspaceStack &stack);
    void collectBackdrops();
    void placeStack(const Pass &pass, const QHash<Layout::WindowId, KWin::EffectWindow *> &windows);
    void placeTransients();
    void updateHolds();
    void disengage();
    std::optional<double> fadeOf(KWin::EffectWindow *window) const;
    bool placeTransformed(WindowPaint &paint, const Placement &placement);
    bool placeFaded(WindowPaint &paint, double t);
    void tracePaint(const WindowPaint &paint, const QRectF &clip);

    const Layout::ZoomModel &m_zoom;
    Layout::OverviewLook m_look;
    AccentColor m_accent;
    VisibilityHolds m_holds;
    DamageHooks m_hooks;
    OverviewPainter m_painter;
    ZoomTrace m_trace;
    QHash<QString, Pass> m_passes;
    QHash<KWin::EffectWindow *, Placement> m_placements;
    QHash<KWin::EffectWindow *, QString> m_backdrops;
    bool m_engaged = false;
};

}
