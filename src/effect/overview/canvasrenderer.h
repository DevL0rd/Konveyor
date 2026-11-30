#pragma once

#include "decorations/accentcolor.h"
#include "layout/overview/canvas.h"
#include "layout/overview/look.h"
#include "layout/overview/zoommodel.h"
#include "overview/damagehooks.h"
#include "overview/overlayart.h"
#include "overview/overlaypainter.h"
#include "overview/overviewhit.h"
#include "overview/overviewsystem.h"
#include "overview/selectionmotion.h"
#include "overview/visibilityholds.h"
#include "overview/zoomtrace.h"

#include <QHash>
#include <QList>
#include <QPointF>
#include <QPointer>
#include <QRectF>
#include <QSet>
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
    void holdStill(bool still) override;

    void prePaintScreen(KWin::ScreenPrePaintData &data, Anim::Duration zoomTime) override;
    void prePaintWindow(KWin::RenderView *view, KWin::EffectWindow *window, KWin::WindowPrePaintData &data) override;
    bool placeWindow(WindowPaint &paint) override;
    void windowPainted(KWin::EffectWindow *window, const OverlayTarget &target) override;
    void paintOverlay(const OverlayTarget &target) override;
    void postPaintScreen() override;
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
        Layout::WindowId id = 0;
        QPointF baseScreen;
        QPointF anchor;
        double zoom = 1;
        int row = 0;
        QRectF rest;
        QRectF screen;
        QRectF painted;
        QRectF clip;
        QRectF reach;
        Config::CornerRadius radius;
        double lift = 1;
        bool visible = false;
    };

    struct Pass
    {
        Layout::WorkspaceStack stack;
        Layout::CanvasFrame frame;
        Layout::LookRamps ramps;
        Layout::WallpaperShift shift;
        double viewRow = 0;
    };

    struct Reveal
    {
        double line = 1;
        double left = 0;
        double right = 0;
        double label = 1;
        double shift = 0;
    };

    void rebuild();
    void addPass(const Layout::WorkspaceStack &stack);
    void collectBackdrops();
    void placeCanvas(const Pass &pass);
    void liftPlacement(Placement &placement, const Pass &pass) const;
    void placeTransients();
    void checkDesktops();
    void updateHolds();
    void disengage();
    std::optional<double> fadeOf(KWin::EffectWindow *window) const;
    bool placeTransformed(WindowPaint &paint, const Placement &placement);
    bool placeFaded(WindowPaint &paint, double t);
    bool placeBackdrop(WindowPaint &paint, const Pass &pass);
    void fadeByDepth(KWin::WindowPaintData &data, const Placement &placement) const;
    void paintBackdrop(const OverlayTarget &target, const Pass &pass, KWin::EffectWindow *desktop);
    void paintScene(const OverlayTarget &target, const Pass &pass);
    void paintVignette(const OverlayTarget &target, const Pass &pass);
    void paintShadows(const OverlayTarget &target, const Pass &pass);
    void paintAmbient(const OverlayTarget &target, const Pass &pass);
    void runScene(const OverlayTarget &target, const QString &output);
    void paintSeparators(const OverlayTarget &target, const Pass &pass, const RingLook &ring);
    void paintLine(const OverlayTarget &target, const SeparatorGeometry &geometry, const QRectF &label, const RingLook &ring,
        const Reveal &reveal, double t);
    QRectF paintLabel(const OverlayTarget &target, const Layout::WorkspaceStack &stack, int row, const SeparatorGeometry &geometry,
        double opacity, double shift);
    Reveal revealOf(const Pass &pass) const;
    void paintHoverGlow(const OverlayTarget &target, const Pass &pass);
    void paintEdgeGlow(const OverlayTarget &target, const Pass &pass);
    std::optional<ShownRing> targetRing(const Pass &pass) const;
    QRectF ringScreen(const Pass &pass, const ShownRing &ring) const;
    void paintBadges(const OverlayTarget &target, const Pass &pass, const RingLook &ring);
    void paintDropHint(const OverlayTarget &target, const Pass &pass, const RingLook &ring);
    void paintSelection(const OverlayTarget &target, const Pass &pass, const RingLook &ring);
    void paintChevrons(const OverlayTarget &target, const Pass &pass);
    void tracePaint(const WindowPaint &paint, const QRectF &clip, const Placement *placement);
    void elevateSelection();
    void releaseElevation();
    void addMotionRepaints() const;
    void addRingRepaint(const Pass &pass, bool pulsing, double margin) const;
    QColor colourOf(const Config::Paint &paint) const;
    double seconds() const;

    const Layout::ZoomModel &m_zoom;
    double m_dim = 0;
    bool m_indicators = true;
    Config::OverviewEffects m_looks;
    SelectionMotion m_motion;
    bool m_still = false;
    bool m_backdropBroken = false;
    Anim::Duration m_time {};
    Anim::Duration m_engagedAt {};
    AccentColor m_accent;
    VisibilityHolds m_holds;
    DamageHooks m_hooks;
    OverlayPainter m_painter;
    ZoomTrace m_trace;
    QHash<QString, Pass> m_passes;
    QHash<KWin::EffectWindow *, Placement> m_placements;
    QHash<KWin::EffectWindow *, QString> m_backdrops;
    QHash<QString, KWin::EffectWindow *> m_sceneAnchors;
    QList<QPointer<KWin::EffectWindow>> m_elevated;
    QSet<QString> m_backdropsDone;
    QSet<QString> m_scenesDone;
    QSet<QString> m_warnedDesktops;
    std::optional<Layout::WindowId> m_selection;
    std::optional<RowReorder> m_reorder;
    std::optional<OverviewHints> m_hints;
    OverlayArt m_art;
    bool m_engaged = false;
};

}
