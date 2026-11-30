#pragma once

#include "layout/engine/engine.h"
#include "layout/overview/canvas.h"
#include "layout/overview/zoommodel.h"
#include "overview/overviewsystem.h"

#include <QHash>
#include <QPointF>
#include <QRectF>
#include <QString>

#include <optional>

namespace KWin
{
class EffectWindow;
}

namespace Konveyor
{

enum class HitKind
{
    Overlay,
    Window,
    Chevron,
    Separator,
    Canvas
};

struct SeparatorGeometry
{
    double y = 0;
    double edge = 0;
    double left = 0;
    double right = 0;
    QRectF label;
    double k = 1;
};

struct CanvasPick
{
    Layout::WorkspaceStack stack;
    Layout::CanvasView view;
    Layout::CanvasFrame frame;
    QHash<Layout::WindowId, KWin::EffectWindow *> windows;
};

struct OverviewHit
{
    HitKind kind = HitKind::Canvas;
    QString output;
    int row = 0;
    Layout::WindowId window = 0;
    std::optional<Layout::EdgeSide> side;
};

class OverviewHits
{
public:
    OverviewHits(OverviewHost &host, const Layout::ZoomModel &zoom);

    bool shown() const;

    static QRectF chevronRect(const Layout::WorkspaceStack &stack, Layout::EdgeSide side);
    static QString separatorText(const Layout::StackWorkspace &workspace);
    static double separatorScreenY(const Layout::WorkspaceStack &stack, const Layout::CanvasView &view, int row);
    static SeparatorGeometry separatorGeometry(const Layout::WorkspaceStack &stack, const Layout::CanvasView &view, int row, double y);

    std::optional<CanvasPick> pickAt(const QPointF &global) const;
    std::optional<CanvasPick> pickOf(const QString &output) const;
    std::optional<OverviewHit> hit(const QPointF &global) const;
    bool isOverlayAt(const QPointF &global) const;
    bool isOverlay(KWin::EffectWindow *window) const;
    int rowAt(const CanvasPick &pick, const QPointF &global) const;
    QPointF canvasPoint(const CanvasPick &pick, const QPointF &global) const;
    QPointF engineLocal(const CanvasPick &pick, const QPointF &global) const;
    std::optional<Layout::CanvasWindow> placed(const CanvasPick &pick, Layout::WindowId id) const;

private:
    std::optional<CanvasPick> build(const Layout::WorkspaceStack &stack) const;
    std::optional<OverviewHit> windowHit(const CanvasPick &pick, const QPointF &global) const;
    std::optional<OverviewHit> chevronHit(const CanvasPick &pick, const QPointF &global) const;
    std::optional<OverviewHit> separatorHit(const CanvasPick &pick, const QPointF &global, bool labelsOnly) const;
    bool carriesWindow(KWin::EffectWindow *window) const;

    OverviewHost &m_host;
    const Layout::ZoomModel &m_zoom;
};

}
