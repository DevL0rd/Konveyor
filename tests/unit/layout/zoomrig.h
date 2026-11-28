#pragma once

#include "../anim/manualclock.h"
#include "layout/overview/zoommodel.h"

#include <QList>
#include <QPointF>
#include <QString>

#include <chrono>
#include <cmath>

using namespace std::chrono_literals;
using Konveyor::Anim::Duration;
using Konveyor::Anim::ManualClock;
using namespace Konveyor::Layout;

namespace ZoomRig
{

inline const QString Output = QStringLiteral("DP-1");

inline WorkspaceStack makeStack()
{
    WorkspaceStack stack;
    stack.output = Output;
    stack.geometry = QRectF(0, 0, 1920, 1080);
    stack.workArea = stack.geometry;
    stack.heightWithGap = 1000;
    stack.activeIndex = 2;
    for (int row = 0; row < 3; ++row) {
        StackWorkspace workspace;
        workspace.id = static_cast<WorkspaceId>(row + 10);
        workspace.index = row + 1;
        workspace.isActive = row == 1;
        workspace.realOrigin = QPointF(0, (row - 1) * 1000.0);
        stack.workspaces.append(workspace);
    }
    return stack;
}

inline KdeState kdeState(double target = 1.0, bool active = false)
{
    return {target, active, 1.2, 180ms};
}

inline ZoomSettings instant()
{
    ZoomSettings settings;
    settings.animate = false;
    return settings;
}

struct Rig
{
    ManualClock clock {Duration::zero()};
    ZoomModel model;
    QList<WorkspaceStack> stacks {makeStack()};
    ZoomFocus focus {Output, QPointF(960, 540)};

    explicit Rig(const ZoomSettings &settings = instant())
        : model(clock, settings)
    { }

    Duration at(std::chrono::milliseconds time)
    {
        clock.setRawNow(Duration(time));
        return Duration(time);
    }

    void evaluate(std::chrono::milliseconds time) { model.evaluate(at(time), stacks); }
};

inline bool near(double a, double b, double epsilon = 1e-6)
{
    return std::abs(a - b) < epsilon;
}
}

using namespace ZoomRig;
