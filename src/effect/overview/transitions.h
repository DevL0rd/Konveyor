#pragma once

#include "overview/overviewsystem.h"

#include <QSet>

namespace Konveyor
{

class VisibilityHolds;

class WorkspaceTransitions final : public Transitions
{
public:
    WorkspaceTransitions(OverviewHost &host, Renderer &renderer);
    ~WorkspaceTransitions() override;

    bool isActive() const override { return host().claim.held(ClaimOwner::Transition) || m_holding; }
    void flushed() override;
    void teardown(bool compositorQuitting) override;

    void desktopSwitching() override;

private:
    QSet<KWin::EffectWindow *> windowsToHold() const;
    void holdLeavingWindows();
    void releaseHolds();
    void claim();
    void releaseClaim();

    Renderer &m_renderer;
    bool m_holding = false;
    bool m_reportedMissingHolds = false;
};

}
