#pragma once

#include "overview/overviewpart.h"

#include <QSet>

namespace Konveyor
{

class CanvasRenderer;
class VisibilityHolds;

class WorkspaceTransitions final : public OverviewPart
{
public:
    WorkspaceTransitions(OverviewHost &host, CanvasRenderer &renderer);
    ~WorkspaceTransitions();

    bool isActive() const { return host().claim.held(ClaimOwner::Transition) || m_holding; }
    void flushed();
    void teardown(bool compositorQuitting);

    void desktopSwitching();

private:
    QSet<KWin::EffectWindow *> windowsToHold() const;
    void holdLeavingWindows();
    void releaseHolds();
    void claim();
    void releaseClaim();

    CanvasRenderer &m_renderer;
    bool m_holding = false;
    bool m_reportedMissingHolds = false;
};

}
