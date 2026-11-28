#include "layout/monitor/monitor.h"

#include "layout/common/geometry.h"

#include <QDebug>

#include <algorithm>
#include <cmath>
#include <utility>

namespace Konveyor::Layout
{

void Monitor::insertWorkspace(Workspace workspace, std::size_t idx, bool activate)
{
    workspace.setOutput(m_area);
    workspace.updateConfig(m_options);

    if (m_options->layout.fixedWorkspaceCount > 0) {
        const auto empty = std::find_if(
            m_workspaces.rbegin(), m_workspaces.rend(), [](const Workspace &existing) { return !existing.isOccupiedOrNamed(); });
        if (empty != m_workspaces.rend()) {
            const std::size_t removed = static_cast<std::size_t>(std::distance(m_workspaces.begin(), empty.base()) - 1);
            m_workspaces.erase(empty.base() - 1);
            if (removed < m_activeWorkspaceIndex) {
                m_activeWorkspaceIndex -= 1;
            }
            m_activeWorkspaceIndex = std::min(m_activeWorkspaceIndex, m_workspaces.size());
        }
        idx = std::min(idx, m_workspaces.size());
    } else if (idx == m_workspaces.size()) {
        idx -= 1;
    }
    if (m_options->layout.fixedWorkspaceCount == 0 && idx == 0 && m_options->layout.emptyWorkspaceAboveFirst && prependEmptyWorkspace()) {
        idx += 1;
    }
    m_workspaces.insert(m_workspaces.begin() + static_cast<std::ptrdiff_t>(idx), std::move(workspace));
    if (idx <= m_activeWorkspaceIndex) {
        m_activeWorkspaceIndex += 1;
    }
    m_activeWorkspaceIndex = std::min(m_activeWorkspaceIndex, m_workspaces.size() - 1);
    if (activate) {
        m_transition.reset();
        activateWorkspace(idx);
    }
    m_transition.reset();
    pruneWorkspaces();
}

bool Monitor::insertEmptyWorkspace(std::size_t idx)
{
    if (m_options->maxWorkspaces && m_workspaces.size() >= static_cast<std::size_t>(*m_options->maxWorkspaces)) {
        qWarning() << "konveyor: not adding an empty workspace on" << m_area.outputName << "because the compositor supports at most"
                   << *m_options->maxWorkspaces << "workspaces";
        return false;
    }
    m_workspaces.insert(m_workspaces.begin() + static_cast<std::ptrdiff_t>(idx), Workspace(m_area, m_clock, m_options, std::nullopt));
    if (idx <= m_activeWorkspaceIndex) {
        m_activeWorkspaceIndex += 1;
    }
    shiftForInsertion(idx);
    return true;
}

bool Monitor::prependEmptyWorkspace()
{
    return insertEmptyWorkspace(0);
}

bool Monitor::appendEmptyWorkspace()
{
    return insertEmptyWorkspace(m_workspaces.size());
}

void Monitor::ensureEdgeEmptyWorkspaces()
{
    if (m_options->layout.fixedWorkspaceCount > 0) {
        return;
    }
    if (m_workspaces.back().isOccupiedOrNamed()) {
        appendEmptyWorkspace();
    }
    if (m_options->layout.emptyWorkspaceAboveFirst && m_workspaces.front().isOccupiedOrNamed()) {
        prependEmptyWorkspace();
    }
}

void Monitor::appendWorkspaces(std::vector<Workspace> workspaces)
{
    if (workspaces.empty()) {
        return;
    }
    for (Workspace &workspace : workspaces) {
        workspace.setOutput(m_area);
        workspace.updateConfig(m_options);
    }

    if (m_options->layout.fixedWorkspaceCount > 0) {
        for (Workspace &workspace : workspaces) {
            insertWorkspace(std::move(workspace), m_workspaces.size(), false);
        }
        return;
    }

    const bool emptyWasFocused = m_activeWorkspaceIndex == m_workspaces.size() - 1;
    Workspace empty = std::move(m_workspaces.back());
    m_workspaces.pop_back();
    for (Workspace &workspace : workspaces) {
        m_workspaces.push_back(std::move(workspace));
    }
    m_workspaces.push_back(std::move(empty));

    if (m_options->layout.emptyWorkspaceAboveFirst && m_workspaces[0].isOccupiedOrNamed()) {
        prependEmptyWorkspace();
    }
    if (emptyWasFocused) {
        m_activeWorkspaceIndex = m_workspaces.size() - 1;
    }
    m_transition.reset();
    pruneWorkspaces();
}

void Monitor::addEmptyWorkspacesAround(std::size_t &workspaceIndex)
{
    if (m_options->layout.fixedWorkspaceCount > 0) {
        return;
    }
    if (workspaceIndex == m_workspaces.size() - 1) {
        appendEmptyWorkspace();
    }
    if (m_options->layout.emptyWorkspaceAboveFirst && workspaceIndex == 0 && prependEmptyWorkspace()) {
        workspaceIndex += 1;
    }
}

std::size_t Monitor::resolveAddWorkspace(const MonitorAddTarget &target, AddTarget &workspaceTarget) const
{
    switch (target.kind) {
    case MonitorAddTarget::Kind::Workspace:
        if (target.columnIndex) {
            workspaceTarget = AddTarget::atColumn(*target.columnIndex);
        }
        return indexOfWorkspace(target.workspace).value_or(m_activeWorkspaceIndex);
    case MonitorAddTarget::Kind::NextTo:
        workspaceTarget = AddTarget::besideWindow(target.window);
        return workspaceOfWindow(target.window).value_or(m_activeWorkspaceIndex);
    case MonitorAddTarget::Kind::Auto:
        break;
    }
    return m_activeWorkspaceIndex;
}

void Monitor::ownWorkspace(std::size_t idx)
{
    if (m_workspaces[idx].name().isEmpty() && m_workspaces[idx].homeUnplugged()) {
        m_workspaces[idx].makeHome(m_area);
    }
}

std::vector<Workspace> Monitor::takeWorkspacesForOutput(const OutputArea &target)
{
    std::vector<Workspace> taken;
    bool stoppedSwitch = false;
    for (std::size_t i = m_workspaces.size(); i > 0; --i) {
        const std::size_t idx = i - 1;
        const Workspace &candidate = m_workspaces[idx];
        if (candidate.homeAffinity(target) <= candidate.homeAffinity(m_area) || !candidate.isOccupiedOrNamed()) {
            continue;
        }
        Workspace workspace = std::move(m_workspaces[idx]);
        m_workspaces.erase(m_workspaces.begin() + static_cast<std::ptrdiff_t>(idx));
        stoppedSwitch = stoppedSwitch || m_transition.has_value();
        m_transition.reset();
        workspace.clearOutput();
        taken.push_back(std::move(workspace));
        const bool keepFirstNamed
            = m_options->layout.fixedWorkspaceCount == 0 && m_options->layout.emptyWorkspaceAboveFirst && m_activeWorkspaceIndex == 1;
        if (idx <= m_activeWorkspaceIndex && m_activeWorkspaceIndex > 0 && !keepFirstNamed) {
            m_activeWorkspaceIndex -= 1;
        }
    }
    if (m_workspaces.empty()) {
        m_workspaces.emplace_back(m_area, m_clock, m_options, std::nullopt);
        m_activeWorkspaceIndex = 0;
    }
    if (m_options->layout.fixedWorkspaceCount > 0 || stoppedSwitch
        || (m_options->layout.emptyWorkspaceAboveFirst && m_workspaces.size() == 2)) {
        pruneWorkspaces();
    }
    std::ranges::reverse(taken);
    return taken;
}

void Monitor::shiftForInsertion(std::size_t idx)
{
    if (m_transition && static_cast<double>(idx) <= m_transition->targetIndex()) {
        m_transition->offset(1);
    }
}

void Monitor::activateWorkspace(std::size_t idx)
{
    if (overviewShown) {
        activateWorkspaceInstant(idx);
        return;
    }
    selectWorkspaceWith(idx, std::nullopt);
}

void Monitor::selectWorkspaceWith(std::size_t idx, const std::optional<Config::AnimationParams> &config)
{
    const double currentIndex = visibleWorkspacePosition();
    if (m_activeWorkspaceIndex != idx) {
        m_previousWorkspaceId = m_workspaces[m_activeWorkspaceIndex].id();
    }
    const std::size_t previousIndex = m_activeWorkspaceIndex;
    m_activeWorkspaceIndex = idx;
    const Config::AnimationParams params = config.value_or(m_options->animations.workspaceSwitch);

    WorkspaceSwipe *gesture = m_transition ? m_transition->swipe() : nullptr;
    if (gesture && gesture->edgeScrollLastTime) {
        gesture->centerIndex = idx;
        gesture->startIndex = static_cast<double>(idx) - (gesture->currentIndex - gesture->startIndex);
        const double previousCurrent = gesture->currentIndex;
        gesture->currentIndex = static_cast<double>(idx);
        gesture->startAnimationFrom(previousCurrent - gesture->currentIndex, m_clock, params);
        return;
    }
    if (previousIndex == idx) {
        return;
    }
    m_transition = WorkspaceTransition::withAnimation(Anim::Animation(m_clock, currentIndex, static_cast<double>(idx), 0.0, params));
}

bool Monitor::clearWorkspaceName(WorkspaceId id)
{
    const auto idx = indexOfWorkspace(id);
    if (!idx) {
        return false;
    }
    m_workspaces[*idx].unname();
    pruneWorkspaces();
    return true;
}

void Monitor::nameWorkspace(std::size_t idx, const QString &name)
{
    m_workspaces[idx].setName(name);
    addEmptyWorkspacesAround(idx);
}

Workspace Monitor::detachWorkspaceAt(std::size_t idx)
{
    if (m_options->layout.fixedWorkspaceCount > 0) {
        Workspace workspace = std::move(m_workspaces[idx]);
        m_workspaces[idx] = Workspace(m_area, m_clock, m_options, std::nullopt);
        workspace.clearOutput();
        m_transition.reset();
        pruneWorkspaces();
        return workspace;
    }
    if (idx == m_workspaces.size() - 1) {
        appendEmptyWorkspace();
    }
    if (m_options->layout.emptyWorkspaceAboveFirst && idx == 0 && prependEmptyWorkspace()) {
        idx += 1;
    }

    Workspace workspace = std::move(m_workspaces[idx]);
    m_workspaces.erase(m_workspaces.begin() + static_cast<std::ptrdiff_t>(idx));
    workspace.clearOutput();

    if (idx <= m_activeWorkspaceIndex && m_activeWorkspaceIndex > 0) {
        m_activeWorkspaceIndex -= 1;
    }
    m_transition.reset();
    pruneWorkspaces();
    return workspace;
}

void Monitor::pruneWorkspaces()
{
    if (m_options->layout.fixedWorkspaceCount > 0) {
        maintainFixedWorkspaces();
        return;
    }
    if (m_transition) {
        return;
    }
    const std::size_t start = m_options->layout.emptyWorkspaceAboveFirst ? 1 : 0;
    for (std::size_t idx = m_workspaces.size() - 1; idx > start; --idx) {
        const std::size_t target = idx - 1;
        if (target == m_activeWorkspaceIndex || m_workspaces[target].isOccupiedOrNamed()) {
            continue;
        }
        m_workspaces.erase(m_workspaces.begin() + static_cast<std::ptrdiff_t>(target));
        if (m_activeWorkspaceIndex > target) {
            m_activeWorkspaceIndex -= 1;
        }
    }
    if (m_options->layout.emptyWorkspaceAboveFirst && m_workspaces.size() == 2 && !m_workspaces[0].isOccupiedOrNamed()
        && !m_workspaces[1].isOccupiedOrNamed()) {
        m_workspaces.erase(m_workspaces.begin() + 1);
        m_activeWorkspaceIndex = 0;
    }
    ensureEdgeEmptyWorkspaces();
}

}
