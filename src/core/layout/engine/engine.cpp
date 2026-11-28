#include "layout/engine/engineprivate.h"

#include "config/loader.h"
#include "config/log.h"
#include "layout/common/geometry.h"
#include "layout/monitor/monitorprofiles.h"

#include <algorithm>
#include <chrono>
#include <utility>

namespace Konveyor::Layout
{

namespace
{

constexpr auto StartupWindow = std::chrono::seconds(60);

std::optional<Config::Layout> layoutForOutput(const Config::Config &config, const QString &name, QSizeF size)
{
    const Config::MonitorProfile *profile = monitorProfileFor(config, name, size);
    const auto output = std::ranges::find_if(
        config.outputs, [&name](const Config::OutputConfig &entry) { return entry.name.compare(name, Qt::CaseInsensitive) == 0; });
    const bool fromProfile = profile && profile->layout;
    const bool fromOutput = output != config.outputs.end() && output->layout;
    if (!fromProfile && !fromOutput) {
        return std::nullopt;
    }
    Config::Layout layout = config.layout;
    if (fromProfile) {
        layout = Config::mergedLayout(layout, *profile->layout);
    }
    if (fromOutput) {
        layout = Config::mergedLayout(layout, *output->layout);
    }
    return layout;
}

}

Engine::Engine(Anim::Clock &clock, Hooks hooks)
    : d(std::make_unique<Private>(clock, std::move(hooks)))
{ }

Engine::~Engine() = default;

void Engine::setNativeDesktopPresentation(bool enabled)
{
    d->nativeDesktopPresentation = enabled;
}

void Engine::setMaxWorkspaces(int count)
{
    d->maxWorkspaces = count;
    d->applyOptions();
}

bool Engine::Private::usesWorkspaceMotion(const Monitor &monitor) const
{
    return !nativeDesktopPresentation || monitor.isWorkspaceTransitioning();
}

std::vector<double> Engine::Private::workspaceRenderOffsets(const Monitor &monitor) const
{
    return usesWorkspaceMotion(monitor) ? monitor.workspaceRenderOffsets() : std::vector<double>(monitor.workspaces().size() + 1, 0.0);
}

void Engine::setConfig(const Config::Config &config)
{
    std::vector<Config::Layout> previous;
    for (const Monitor &monitor : d->monitors) {
        previous.push_back(monitor.layoutOverride() ? *monitor.layoutOverride() : d->config.layout);
    }
    const QList<Config::NamedWorkspace> previousNamed = d->config.workspaces;
    d->config = config;
    d->forgetRemovedWorkspaceNames(previousNamed);
    d->applyOptions();
    d->applyNamedWorkspaceLayouts();
    d->applyNamedWorkspaceHomes(previousNamed);
    for (std::size_t idx = 0; idx < previous.size(); ++idx) {
        d->reflowMonitorLayout(d->monitors[idx], previous[idx]);
    }
    d->ensureNamedWorkspaces();
    for (Workspace *workspace : d->allWorkspaces()) {
        for (const TileRef &ref : workspace->renderedTilesMut(false)) {
            ref.tile->window().markRulesDirty();
        }
    }
    d->refresh();
}

Engine::Private::Private(Anim::Clock &clockRef, Hooks engineHooks)
    : clock(clockRef)
    , hooks(std::move(engineHooks))
    , options(makeOptions(optionsFromConfig(Config::Config())))
    , startupTime(clockRef.rawNow())
{ }

bool Engine::Private::atStartup() const
{
    return Anim::saturatingSub(clock.rawNow(), startupTime) < Anim::Duration(StartupWindow);
}

Anim::Duration Engine::timeUntilStartupEnds() const
{
    return Anim::saturatingSub(Anim::saturatingAdd(d->startupTime, Anim::Duration(StartupWindow)), d->clock.rawNow());
}

void Engine::runWidgetTool(const QString &name, const QStringList &arguments) const
{
    if (d->hooks.runWidgetTool) {
        d->hooks.runWidgetTool(name, arguments);
    }
}

void Engine::refreshRules()
{
    d->refresh();
}

void Engine::addOutput(const OutputInfo &output)
{
    qCInfo(lcKonveyor) << "konveyor: output added" << output.name << output.geometry << "work area" << output.workArea << "scale"
                       << output.scale;
    if (d->monitorIndexByName(output.name)) {
        updateOutput(output);
        return;
    }
    d->outputInfos.insert(output.name, output);
    const OutputArea area = d->areaFor(output);

    std::vector<Workspace> taken;
    if (d->monitors.empty()) {
        taken = std::move(d->orphanWorkspaces);
        d->orphanWorkspaces.clear();
    } else {
        for (Monitor &monitor : d->monitors) {
            std::ranges::move(monitor.takeWorkspacesForOutput(area), std::back_inserter(taken));
        }
    }

    std::optional<WorkspaceId> toActivate;
    if (const auto it = d->lastActiveWorkspace.constFind(output.name); it != d->lastActiveWorkspace.constEnd()) {
        toActivate = *it;
        d->lastActiveWorkspace.erase(d->lastActiveWorkspace.find(output.name));
    }

    d->monitors.emplace_back(
        area, std::move(taken), toActivate, d->clock, d->options, layoutForOutput(d->config, output.name, output.geometry.size()));
    d->monitors.back().overviewOpen = d->overviewOpen;
    d->refresh();
}

void Engine::updateOutput(const OutputInfo &output)
{
    qCInfo(lcKonveyor) << "konveyor: output changed" << output.name << output.geometry << "work area" << output.workArea << "scale"
                       << output.scale;
    if (!d->monitorIndexByName(output.name)) {
        addOutput(output);
        return;
    }
    Monitor *monitor = d->monitorByName(output.name);
    if (d->outputInfos.value(output.name).geometry.topLeft() != output.geometry.topLeft()) {
        for (Workspace &workspace : monitor->workspaces()) {
            workspace.clearLockedOutputCovers();
        }
    }
    d->outputInfos.insert(output.name, output);
    monitor->setArea(d->areaFor(output));
    const Config::Layout previous = monitor->layoutOverride() ? *monitor->layoutOverride() : d->config.layout;
    monitor->setLayoutOverride(layoutForOutput(d->config, output.name, output.geometry.size()));
    monitor->updateConfig(d->options);
    d->reflowMonitorLayout(*monitor, previous);
    d->refresh();
}

void Engine::removeOutput(const QString &name)
{
    qCInfo(lcKonveyor) << "konveyor: output removed" << name;
    const auto idx = d->monitorIndexByName(name);
    if (!idx) {
        return;
    }
    const bool draggedHere = d->windowDrag && d->windowDrag->output.compare(name, Qt::CaseInsensitive) == 0;
    if (d->windowDrag && d->monitors.size() == 1) {
        d->interactiveMoveFinish();
    }
    d->lastActiveWorkspace.insert(name, d->monitors[*idx].activeWorkspace().id());
    std::vector<Workspace> workspaces = d->monitors[*idx].releaseWorkspaces();
    d->monitors.erase(d->monitors.begin() + static_cast<std::ptrdiff_t>(*idx));
    d->outputInfos.remove(name);
    if (d->activeMonitorIndex >= *idx && d->activeMonitorIndex > 0) {
        d->activeMonitorIndex -= 1;
    }

    d->sendHome(std::move(workspaces));
    if (draggedHere && d->windowDrag) {
        d->moveDragToActiveOutput();
    }
    d->refresh();
}

void Engine::focusOutput(const QString &name)
{
    if (const auto idx = d->monitorIndexByName(name)) {
        d->activeMonitorIndex = *idx;
        d->refresh();
    }
}

std::optional<QString> Engine::focusedOutput() const
{
    if (d->monitors.empty()) {
        return std::nullopt;
    }
    return d->monitors[std::min(d->activeMonitorIndex, d->monitors.size() - 1)].outputName();
}

void Engine::focusWorkspace(const QString &output, int index)
{
    qCInfo(lcKonveyor) << "konveyor: focusing workspace" << index << "on" << output;
    const auto idx = d->monitorIndexByName(output);
    if (!idx || index < 1) {
        return;
    }
    d->monitors[*idx].activateWorkspaceInstant(static_cast<std::size_t>(index - 1));
    d->activeMonitorIndex = *idx;
    d->refresh();
}

bool Engine::activateWorkspaceInstant(const QString &output, int index)
{
    const auto idx = d->monitorIndexByName(output);
    if (!idx || index < 1 || static_cast<std::size_t>(index) > d->monitors[*idx].workspaces().size()) {
        return false;
    }
    d->monitors[*idx].activateWorkspaceInstant(static_cast<std::size_t>(index - 1));
    d->activeMonitorIndex = *idx;
    d->refresh();
    return true;
}

bool Engine::isWorkspaceTransitioning() const
{
    return std::ranges::any_of(d->monitors, &Monitor::isWorkspaceTransitioning);
}

bool Engine::isOverviewOpen() const
{
    return d->overviewOpen;
}

void Engine::setOverviewOpen(bool open)
{
    if (!d->config.overview.enabled && d->overviewOpen == open) {
        return;
    }
    d->requestOverview(open ? OverviewRequest::Open : OverviewRequest::Close);
}

void Engine::setOverviewShown(bool shown)
{
    d->setOverviewState(shown);
    for (Monitor &monitor : d->monitors) {
        monitor.overviewShown = shown;
    }
}

void Engine::Private::requestOverview(OverviewRequest request)
{
    if (config.overview.enabled) {
        if (!hooks.requestOverview) {
            qCWarning(lcKonveyor) << "konveyor: the overview request was dropped: the overview is on but no zoom hook is installed";
            return;
        }
        hooks.requestOverview(request);
        return;
    }
    if (request == OverviewRequest::Toggle) {
        setOverviewState(!overviewOpen);
        if (hooks.toggleOverview) {
            hooks.toggleOverview();
        }
        return;
    }
    const bool open = request == OverviewRequest::Open;
    setOverviewState(open);
    if (hooks.setOverviewOpen) {
        hooks.setOverviewOpen(open);
    }
}

void Engine::Private::setOverviewState(bool open)
{
    overviewOpen = open;
    for (Monitor &monitor : monitors) {
        monitor.overviewOpen = open;
    }
}

void Engine::tickAnimations()
{
    d->continueEdgeScroll();
    for (Monitor &monitor : d->monitors) {
        monitor.tickAnimations();
    }
    for (Workspace &workspace : d->orphanWorkspaces) {
        workspace.tickAnimations();
    }
    if (d->windowDrag && d->windowDrag->tile) {
        d->windowDrag->tile->tickAnimations();
    }
    d->refresh();
}

bool Engine::isAnimating() const
{
    const bool dragAnimating = d->windowDrag && d->windowDrag->tile && d->windowDrag->tile->isAnimating();
    return d->edgeScrolling || dragAnimating || std::ranges::any_of(d->monitors, &Monitor::isAnimating);
}

QString monitorProfileName(const Config::Config &config, const OutputArea &area)
{
    const Config::MonitorProfile *profile = monitorProfileFor(config, area.outputName, area.viewSize);
    return profile ? profile->name : QString();
}

void Engine::Private::applyOptions()
{
    Options resolved = optionsFromConfig(config);
    resolved.maxWorkspaces = maxWorkspaces;
    options = makeOptions(std::move(resolved));
    clock.applyConfig(config.animations);
    for (Monitor &monitor : monitors) {
        monitor.setLayoutOverride(layoutForOutput(config, monitor.outputName(), monitor.area().viewSize));
        monitor.updateConfig(options);
    }
    for (Workspace &workspace : orphanWorkspaces) {
        workspace.updateConfig(options);
    }
}

}
