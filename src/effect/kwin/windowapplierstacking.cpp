#include "kwin/windowapplier.h"

#include "kwin/windowregistry.h"

#include <window.h>
#include <workspace.h>

#include <QScopedValueRollback>

#include <algorithm>
#include <tuple>

namespace Konveyor
{

void WindowApplier::restack(const QList<Layout::WindowState> &states)
{
    const QScopedValueRollback guard(m_applying, true);
    applyStacking(states);
}

void WindowApplier::applyStacking(const QList<Layout::WindowState> &states)
{
    QList<const Layout::WindowState *> ordered;
    for (const Layout::WindowState &state : states) {
        ordered.append(&state);
    }
    std::ranges::stable_sort(ordered, [](const Layout::WindowState *a, const Layout::WindowState *b) {
        return std::tie(a->output, a->workspace, a->stackingIndex) < std::tie(b->output, b->workspace, b->stackingIndex);
    });
    qsizetype lowerGroupTop = -1;
    qsizetype currentGroupTop = -1;
    const Layout::WindowState *previous = nullptr;
    for (const Layout::WindowState *state : ordered) {
        KWin::Window *window = m_windows.windowOf(state->id);
        if (!window) {
            continue;
        }
        if (!previous || previous->output != state->output || previous->workspace != state->workspace) {
            lowerGroupTop = -1;
            currentGroupTop = -1;
        } else if (previous->stackingIndex != state->stackingIndex) {
            lowerGroupTop = std::max(lowerGroupTop, currentGroupTop);
        }
        previous = state;
        if (KWin::workspace()->stackingOrder().indexOf(window) < lowerGroupTop) {
            KWin::workspace()->raiseWindow(window);
        }
        currentGroupTop = std::max(currentGroupTop, KWin::workspace()->stackingOrder().indexOf(window));
    }
}

}
