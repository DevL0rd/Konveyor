#pragma once

#include "layout/engine/engineprivate.h"

#include <optional>

namespace Konveyor::Layout
{

struct RingHandover
{
    double opacity = 1.0;
    std::optional<WindowId> carrier;
};

ResolvedPaint paintFor(const Config::Border &border, bool urgent, bool active);
DecorationState decorationFor(const Config::Border &border, bool enabled, bool urgent, bool active);
RingHandover ringHandoverFor(const Engine::Private &engine, const WorkspaceRenderContext &context, const Workspace &workspace);
DecorationState focusRingFor(const Tile &tile, bool coversOutput, const RingHandover &ring);

}
