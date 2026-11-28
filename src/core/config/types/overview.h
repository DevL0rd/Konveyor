#pragma once

#include <QString>

namespace Konveyor::Config
{

struct Overview
{
    bool enabled = true;
    double zoom = 0.5;
    double cardGap = 48;
    double cardRadius = 12;
    double backdropDim = 0.4;
    bool offscreenIndicators = true;
    bool operator==(const Overview &) const = default;
};

enum class MinimapWindows
{
    Live,
    Outlines
};

struct Minimap
{
    bool enabled = true;
    int delayMs = 200;
    double size = 0.2;
    MinimapWindows windows = MinimapWindows::Live;
    bool shortcutHint = true;
    bool operator==(const Minimap &) const = default;
};

struct Zoom
{
    bool magnifier = true;
    double touchpadSpeed = 0.004;
    bool operator==(const Zoom &) const = default;
};

}
