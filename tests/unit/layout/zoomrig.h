#pragma once

#include "../anim/manualclock.h"
#include "canvasrig.h"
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
    return CanvasRig::makeStack(Output);
}

inline WorkspaceStack makeWide()
{
    return CanvasRig::makeWide(Output);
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

    explicit Rig(const ZoomSettings &settings = instant(), QList<WorkspaceStack> stackList = {})
        : model(clock, settings)
    {
        if (!stackList.isEmpty()) {
            stacks = stackList;
        }
        model.setFocus(focus);
        model.evaluate(Duration::zero(), stacks);
    }

    Duration at(std::chrono::milliseconds time)
    {
        clock.setRawNow(Duration(time));
        return Duration(time);
    }

    void evaluate(std::chrono::milliseconds time) { model.evaluate(at(time), stacks); }

    QPointF openOverviewCamera()
    {
        model.zoomTo(ZoomTarget::Overview, at(std::chrono::milliseconds(0)));
        evaluate(std::chrono::milliseconds(16));
        return model.frame(Output)->camera;
    }

    double overviewLog() const { return std::log(model.limits()->overview); }
    double floorLog() const { return std::log(model.limits()->floor); }
};

inline bool near(double a, double b, double epsilon = 1e-6)
{
    return std::abs(a - b) < epsilon;
}

inline bool near(QPointF a, QPointF b, double epsilon = 1e-6)
{
    return near(a.x(), b.x(), epsilon) && near(a.y(), b.y(), epsilon);
}
}

using namespace ZoomRig;
