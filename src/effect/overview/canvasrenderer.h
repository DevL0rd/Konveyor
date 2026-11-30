#pragma once

#include "decorations/accentcolor.h"
#include "layout/overview/canvas.h"
#include "layout/overview/zoommodel.h"
#include "overview/damagehooks.h"
#include "overview/overlayart.h"
#include "overview/overlaypainter.h"
#include "overview/overviewhit.h"
#include "overview/overviewsystem.h"
#include "overview/visibilityholds.h"
#include "overview/zoomtrace.h"

#include <QHash>
#include <QPointF>
#include <QRectF>
#include <QString>

#include <map>
#include <memory>
#include <optional>

namespace Konveyor
{

class CanvasRenderer final : public Renderer
{
public:
    CanvasRenderer(OverviewHost &host, const Layout::ZoomModel &zoom);
    ~CanvasRenderer() override;

    bool isActive() const override { return m_engaged; }
    void configChanged(const Config::Config &config) override;
    void screenLocked(bool locked) override;
    void teardown(bool compositorQuitting) override;

    void prePaintScreen(KWin::ScreenPrePaintData &data, Anim::Duration zoomTime) override;
    void prePaintWindow(KWin::RenderView *view, KWin::EffectWindow *window, KWin::WindowPrePaintData &data) override;
    bool placeWindow(WindowPaint &paint) override;
    void paintOverlay(const OverlayTarget &target) override;
    void setSelection(std::optional<Layout::WindowId> window) override { m_selection = window; }
    void setReorder(const std::optional<RowReorder> &reorder) override { m_reorder = reorder; }
    void setHints(const std::optional<OverviewHints> &hints) override;
    VisibilityHolds *holds() override { return &m_holds; }
    QString setTrace(bool on) override;
    QJsonDocument trace() const override;
    bool tracing() const override { return m_trace.isRecording(); }
    void addFrameCpu(std::chrono::nanoseconds cpu) override { m_trace.addCpu(cpu); }

private:
    struct Placement
    {
        QString output;
        KWin::EffectWindow *base = nullptr;
        QPointF baseScreen;
        QPointF anchor;
        double zoom = 1;
        int row = 0;
        QRectF screen;
        QRectF painted;
        QRectF clip;
        bool visible = false;
    };

    struct Pass
    {
        Layout::WorkspaceStack stack;
        Layout::CanvasFrame frame;
    };

    void rebuild();
    void addPass(const Layout::WorkspaceStack &stack);
    void collectBackdrops();
    void placeCanvas(const Pass &pass);
    void placeTransients();
    void updateHolds();
    void disengage();
    std::optional<double> fadeOf(KWin::EffectWindow *window) const;
    bool placeTransformed(WindowPaint &paint, const Placement &placement);
    bool placeFaded(WindowPaint &paint, double t);
    void paintSeparators(const OverlayTarget &target, const Pass &pass, const RingLook &ring);
    void paintLine(const OverlayTarget &target, const SeparatorGeometry &geometry, const QRectF &label, const RingLook &ring, double t);
    QRectF paintLabel(
        const OverlayTarget &target, const Layout::WorkspaceStack &stack, int row, const SeparatorGeometry &geometry, double t);
    void paintBadges(const OverlayTarget &target, const Pass &pass, const RingLook &ring);
    void paintDropHint(const OverlayTarget &target, const Pass &pass, const RingLook &ring);
    void paintSelection(const OverlayTarget &target, const Pass &pass, const RingLook &ring);
    void paintChevrons(const OverlayTarget &target, const Pass &pass);
    void tracePaint(const WindowPaint &paint, const QRectF &clip, const Placement *placement);

    const Layout::ZoomModel &m_zoom;
    double m_dim = 0;
    bool m_indicators = true;
    AccentColor m_accent;
    VisibilityHolds m_holds;
    DamageHooks m_hooks;
    OverlayPainter m_painter;
    ZoomTrace m_trace;
    QHash<QString, Pass> m_passes;
    QHash<KWin::EffectWindow *, Placement> m_placements;
    QHash<KWin::EffectWindow *, QString> m_backdrops;
    std::optional<Layout::WindowId> m_selection;
    std::optional<RowReorder> m_reorder;
    std::optional<OverviewHints> m_hints;
    OverlayArt m_art;
    bool m_engaged = false;
};

}
