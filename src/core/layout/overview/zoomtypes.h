#pragma once

#include "anim/duration.h"
#include "config/types.h"

#include <QPointF>
#include <QString>

#include <chrono>
#include <cmath>

namespace Konveyor::Layout
{

inline constexpr double ZoomEpsilon = 1e-6;

struct OverviewLook
{
    double cardGap = 48;
    double cardRadius = 12;
    double backdropDim = 0.4;
    bool operator==(const OverviewLook &) const = default;
};

struct ZoomSettings
{
    double overviewZoom = 0.5;
    OverviewLook look;
    bool magnifier = true;
    double touchpadSpeed = 0.004;
    Config::AnimationParams spring {true, Config::SpringParams {1.0, 700, 0.0001}};
    bool animate = true;
    Anim::Duration projection = std::chrono::milliseconds(150);
    double rubberStrength = 0.25;

    double overviewLog() const { return std::log(overviewZoom); }
    bool operator==(const ZoomSettings &) const = default;
};

ZoomSettings zoomSettingsFrom(const Config::Config &config);

struct ZoomFocus
{
    QString output;
    QPointF point;
    bool operator==(const ZoomFocus &) const = default;
};

struct KdeState
{
    double target = 1.0;
    bool active = false;
    double step;
    Anim::Duration stepTime;
};

struct ZoomFrame
{
    double u = 0;
    double z = 1;
    double t = 0;
    QPointF camera;
    bool operator==(const ZoomFrame &) const = default;
};

enum class ZoomDevice
{
    Wheel,
    TouchpadPinch,
    TouchscreenPinch,
    TouchpadScroll
};

enum class ZoomTarget
{
    Workspace,
    Overview
};

enum class ZoomPhase
{
    Rest,
    Direct,
    Settling,
    AwaitingKdeRest
};

struct ReturnWorkspace
{
    QString output;
    int row = 0;
    bool operator==(const ReturnWorkspace &) const = default;
};

}
