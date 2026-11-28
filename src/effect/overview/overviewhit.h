#pragma once

#include "layout/engine/engine.h"
#include "layout/overview/stackgeometry.h"
#include "layout/overview/zoommodel.h"
#include "overview/overviewsystem.h"

#include <QHash>
#include <QPointF>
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
    Card,
    Backdrop
};

struct StackPick
{
    Layout::WorkspaceStack stack;
    Layout::StackResult result;
    QHash<Layout::WindowId, KWin::EffectWindow *> windows;
    double t = 0;
};

struct OverviewHit
{
    HitKind kind = HitKind::Backdrop;
    QString output;
    int row = 0;
    Layout::WindowId window = 0;
};

class OverviewHits
{
public:
    OverviewHits(OverviewHost &host, const Layout::ZoomModel &zoom);

    void configChanged(const Config::Config &config);
    bool shown() const;

    std::optional<StackPick> pickAt(const QPointF &global) const;
    std::optional<StackPick> pickOf(const QString &output) const;
    std::optional<OverviewHit> hit(const QPointF &global) const;
    bool isOverlayAt(const QPointF &global) const;
    bool isOverlay(KWin::EffectWindow *window) const;
    int rowAt(const StackPick &pick, const QPointF &global) const;
    QPointF engineLocal(const StackPick &pick, const QPointF &global) const;
    double rowsPerPixel(const StackPick &pick) const;

private:
    std::optional<StackPick> build(const Layout::WorkspaceStack &stack) const;
    std::optional<OverviewHit> windowHit(const StackPick &pick, const QPointF &global) const;
    bool carriesCard(KWin::EffectWindow *window) const;

    OverviewHost &m_host;
    const Layout::ZoomModel &m_zoom;
    Layout::OverviewLook m_look;
};

}
