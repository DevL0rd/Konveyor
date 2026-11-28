#pragma once

#include "decorations/accentcolor.h"
#include "layout/overview/minimapgeometry.h"
#include "layout/overview/zoommodel.h"
#include "overview/damagehooks.h"
#include "overview/minimaphint.h"
#include "overview/minimappainter.h"
#include "overview/minimappointerfilter.h"
#include "overview/overviewsystem.h"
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
    void windowPainted(WindowPaint &paint) override;
    void postPaintScreen() override;
    void setHeld(bool held) override;
    bool canShow() const override;

private:
    struct Copy
    {
        KWin::EffectWindow *window = nullptr;
        Layout::WindowId id = 0;
        int row = 0;
        QRectF from;
        QRectF to;
    };

    struct CardMorph
    {
        Layout::PlacedCard card;
        QRectF from;
        QRectF to;
    };

    struct Snapshot
    {
        Layout::MinimapLayout layout;
        double radius = 0;
        QHash<Layout::WindowId, QRectF> windows;
        QHash<Layout::WorkspaceId, QRectF> cards;
    };

    struct Map
    {
        Layout::WorkspaceStack stack;
        Layout::MinimapLayout layout;
        QList<CardMorph> cards;
        QList<Copy> copies;
        KWin::EffectWindow *topmost = nullptr;
        double t = 0;
        double fromRadius = 0;
        QRectF bounds;
    };

    struct Target
    {
        std::optional<int> row;
        std::optional<Layout::WindowId> window;
    };

    void apply(const Config::Config &config);
    bool usable() const;
    bool heldVisible() const;
    bool outputBlocked(const Layout::WorkspaceStack &stack) const;
    KWin::EffectWindow *topmostOn(const Layout::WorkspaceStack &stack);
    void rebuild();
    std::optional<Map> heldMap(const Layout::WorkspaceStack &stack);
    std::optional<Map> expandMap(const Layout::WorkspaceStack &stack);
    QList<Copy> copiesOf(const Layout::WorkspaceStack &stack, const Layout::StackResult &result, double t) const;
    void updateHolds();
    bool expandOver() const;
    bool hide();
    const Map *mapAt(const QPointF &position) const;
    bool covers(const QPointF &position) const;
    static Target targetAt(const Map &map, const QPointF &position);
    void clicked(const QPointF &position);
    Snapshot snapshotOf(const Map &map) const;
    QRectF hintRect(const Map &map) const;
    static QRectF cardRect(const Map &map, int row, double t);

    void draw(const WindowPaint &paint, const Map &map);
    void drawCopy(const WindowPaint &paint, const Copy &copy, const QRectF &target, const QRectF &clip, double radius, double opacity);
    void drawHint(const WindowPaint &paint, const Map &map, double opacity);
    QColor colorOf(const Config::Paint &paint) const;

    ZoomController &m_zoom;
    Layout::OverviewLook m_look;
    Layout::MinimapLook m_minimapLook;
    double m_overviewZoom = 0.5;
    Config::MinimapWindows m_windows = Config::MinimapWindows::Live;
    bool m_showHint = true;
    bool m_enabled = false;
    bool m_held = false;
    bool m_repaintAfter = false;
    bool m_locked = false;
    bool m_reportedNoOverview = false;
    bool m_reportedNoOpenGL = false;
    AccentColor m_accent;
    VisibilityHolds m_holds;
    DamageHooks m_hooks;
    MinimapPainter m_painter;
    MinimapHint m_hint;
    QHash<QString, Map> m_maps;
    QHash<QString, Snapshot> m_expand;
    QSet<QString> m_reportedBare;
    MinimapPointerFilter m_filter;
};

}
