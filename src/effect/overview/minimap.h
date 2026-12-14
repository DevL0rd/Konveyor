#pragma once

#include "decorations/accentcolor.h"
#include "layout/overview/look.h"
#include "layout/overview/minimapgeometry.h"
#include "layout/overview/zoommodel.h"
#include "overview/damagehooks.h"
#include "overview/minimappointerfilter.h"
#include "overview/overlayart.h"
#include "overview/overlaypainter.h"
#include "overview/overviewsystem.h"
#include "overview/textpill.h"
#include "overview/visibilityholds.h"

#include <QHash>
#include <QList>
#include <QPointF>
#include <QRectF>
#include <QSet>
#include <QString>

#include <optional>

namespace Konveyor
{

class ZoomController;

class StackMinimap final : public Minimap
{
public:
    StackMinimap(OverviewHost &host, ZoomController &zoom);
    ~StackMinimap() override;

    bool isActive() const override;
    void configChanged(const Config::Config &config) override;
    void outputRemoved(const QString &name) override;
    void screenLocked(bool locked) override;
    void teardown(bool compositorQuitting) override;

    void prePaintScreen(KWin::ScreenPrePaintData &data, Anim::Duration zoomTime) override;
    void paintOverlay(const OverlayTarget &target) override;
    void postPaintScreen() override;
    void setHeld(bool held) override;
    bool canShow() const override;
    bool holdsForCopies(KWin::EffectWindow *window) const override { return m_holds.isHeld(window); }

private:
    struct Copy
    {
        KWin::EffectWindow *window = nullptr;
        Layout::WindowId id = 0;
        QRectF from;
        QRectF to;
        Config::CornerRadius radius;
        bool operator==(const Copy &) const = default;
    };

    struct RowKey
    {
        QRectF rect;
        LabelLook look;
        bool operator==(const RowKey &) const = default;
    };

    struct CardLook
    {
        double shown = 1;
        Layout::LookRamps ramps;
        Layout::WallpaperShift wallpaper;
    };

    struct Map
    {
        Layout::MinimapLayout layout;
        QRectF workArea;
        QRectF screens;
        Config::CornerRadius radius;
        std::optional<Layout::WindowId> focus;
        QHash<QString, int> activeRows;
        QList<Copy> copies;
        QList<RowKey> keys;
        QList<RowKey> reach;
        double t = 0;
        bool expanding = false;
        CardLook look;
        QRectF bounds;
    };

    struct Look
    {
        QColor ring;
        QColor fill;
        QColor outline;
    };

    struct Backdrop
    {
        KWin::GLTexture *texture = nullptr;
        KWin::EffectWindow *window = nullptr;
        QRectF geometry;
    };

    void apply(const Config::Config &config);
    bool usable() const;
    bool shownNow() const;
    std::optional<QString> focusOutput() const;
    std::optional<Layout::WorkspaceStack> hostStack(const QList<Layout::WorkspaceStack> &stacks) const;
    bool outputBlocked(const Layout::WorkspaceStack &stack) const;
    void rebuild();
    void replace(std::optional<Map> map);
    std::optional<Map> heldMap(const QList<Layout::WorkspaceStack> &stacks);
    std::optional<Map> expandMap(const QList<Layout::WorkspaceStack> &stacks);
    Map mapOf(const Layout::MinimapLayout &layout, const Layout::WorkspaceStack &home, const QList<Layout::WorkspaceStack> &stacks);
    QList<Copy> copiesOf(const Layout::MinimapLayout &layout);
    CardLook cardLook(const Layout::WorkspaceStack &stack, double t) const;
    QHash<Layout::WindowId, QRectF> overviewRects(const QList<Layout::WorkspaceStack> &stacks, double &t) const;
    void updateHolds();
    bool expandOver() const;
    bool hide();
    bool covers(const QPointF &position) const;
    void clicked(const QPointF &position);
    QRectF hintRect(const QRectF &rect) const;
    Config::CornerRadius radiusOf(Layout::WindowId id) const;

    void draw(const OverlayTarget &target, const Map &map, bool onHost);
    void drawBackground(const OverlayTarget &target, const Map &map, const Backdrop &backdrop, const QColor &text);
    bool drawCard(const OverlayTarget &target, const Map &map, const Backdrop &backdrop, const QRectF &rect, double opacity);
    void drawSeparators(const OverlayTarget &target, const Map &map);
    void drawCopies(const OverlayTarget &target, const Map &map, const Look &look);
    void drawRing(const OverlayTarget &target, const Map &map, const Look &look);
    void drawHint(const OverlayTarget &target, const Map &map);
    void drawRowKeys(const OverlayTarget &target, const Map &map);
    QList<RowKey> rowKeysOf(const Layout::MinimapLayout &layout) const;
    QList<RowKey> reachKeysOf(const Layout::MinimapLayout &layout, const QRectF &screen) const;
    KWin::EffectWindow *desktopOf(const QString &output);
    QColor colorOf(const Config::Paint &paint) const;

    ZoomController &m_zoom;
    Layout::MinimapLook m_look;
    Config::MinimapWindows m_windows = Config::MinimapWindows::Live;
    double m_dim = 0;
    bool m_showHint = true;
    bool m_enabled = false;
    bool m_held = false;
    bool m_repaintAfter = false;
    bool m_locked = false;
    bool m_reportedNoOverview = false;
    bool m_reportedNoOpenGL = false;
    bool m_reportedNoFocus = false;
    bool m_cardBroken = false;
    AccentColor m_accent;
    VisibilityHolds m_holds;
    DamageHooks m_hooks;
    OverlayPainter m_painter;
    TextPill m_hint;
    OverlayArt m_art;
    QString m_hintText;
    std::optional<Map> m_map;
    std::optional<Layout::MinimapLayout> m_expand;
    QSet<Layout::WindowId> m_reportedMissing;
    QSet<QString> m_reportedNoDesktop;
    MinimapPointerFilter m_filter;
};

}
