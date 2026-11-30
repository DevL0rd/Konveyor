#pragma once

#include <QString>

namespace Konveyor::Config
{

struct Overview
{
    bool enabled = true;
    double backdropDim = 0.2;
    bool offscreenIndicators = true;
    bool operator==(const Overview &) const = default;
};

enum class MinimapWindows
{
    Live,
    Outlines
};

enum class MinimapWorkspaces
{
    Current,
    Adjacent,
    All
};

struct Minimap
{
    bool enabled = true;
    int delayMs = 200;
    double size = 0.2;
    double maxWidth = 0.3;
    MinimapWorkspaces workspaces = MinimapWorkspaces::Current;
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
