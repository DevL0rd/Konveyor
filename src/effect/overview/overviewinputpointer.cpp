#include "overview/overviewinput.h"

#include "config/log.h"

#include <effect/effecthandler.h>
#include <effect/effectwindow.h>
#include <input_event.h>

#include <QGuiApplication>
#include <QLineF>
#include <QStyleHints>

namespace Konveyor
{

void OverviewInteraction::pointerMoved(const QPointF &position)
{
    if (!m_press) {
        return;
    }
    switch (m_press->mode) {
    case Mode::Pending:
        if (QLineF(m_press->start, position).length() >= QGuiApplication::styleHints()->startDragDistance()) {
            moveBeyondThreshold(position);
        }
        break;
    case Mode::DragWindow:
        dragWindowTo(position);
        break;
    case Mode::Reorder:
        if (const std::optional<StackPick> pick = m_hits.pickOf(m_press->hit.output)) {
            m_press->target = m_hits.rowAt(*pick, position);
        }
        break;
    case Mode::Dead:
        break;
    }
}

void OverviewInteraction::pointerButton(const KWin::PointerButtonEvent &event)
{
    if (event.button != Qt::LeftButton) {
        return;
    }
    if (event.state == KWin::PointerButtonState::Pressed) {
        press(event.position);
    } else {
        release();
    }
}

void OverviewInteraction::press(const QPointF &position)
{
    if (m_press) {
        return;
    }
    const std::optional<OverviewHit> hit = m_hits.hit(position);
    if (!hit || hit->kind == HitKind::Overlay) {
        return;
    }
    Press started;
    started.hit = *hit;
    started.start = position;
    started.target = hit->row;
    m_press = started;
}

void OverviewInteraction::release()
{
    if (!m_press) {
        return;
    }
    const Press finished = *m_press;
    switch (finished.mode) {
    case Mode::Pending:
        m_press.reset();
        click(finished.hit);
        break;
    case Mode::DragWindow:
        endWindowDrag(false);
        m_press.reset();
        break;
    case Mode::Reorder:
        commitReorder();
        m_press.reset();
        break;
    case Mode::Dead:
        m_press.reset();
        break;
    }
}

void OverviewInteraction::moveBeyondThreshold(const QPointF &position)
{
    switch (m_press->hit.kind) {
    case HitKind::Window:
        beginWindowDrag(position);
        break;
    case HitKind::Card:
        m_press->mode = Mode::Reorder;
        break;
    case HitKind::Backdrop:
    case HitKind::Overlay:
        m_press->mode = Mode::Dead;
        break;
    }
}

void OverviewInteraction::beginWindowDrag(const QPointF &position)
{
    const std::optional<StackPick> pick = m_hits.pickAt(m_press->start);
    const Layout::WindowId id = m_press->hit.window;
    if (!pick || !host().changeEngine().beginWindowDrag(id, m_hits.engineLocal(*pick, m_press->start))) {
        qCWarning(lcKonveyor) << "konveyor: the overview could not start dragging window" << id;
        m_press->mode = Mode::Dead;
        return;
    }
    m_press->mode = Mode::DragWindow;
    if (pick->windows.contains(id)) {
        m_press->lifted = pick->windows.value(id);
        KWin::effects->setElevatedWindow(m_press->lifted, true);
    }
    dragWindowTo(position);
}

void OverviewInteraction::dragWindowTo(const QPointF &position)
{
    const std::optional<StackPick> pick = m_hits.pickAt(position);
    if (pick) {
        Layout::Engine &engine = host().changeEngine();
        engine.updateWindowDrag(m_hits.engineLocal(*pick, position), pick->stack.output);
        engine.setWindowDragWorkspace(pick->stack.workspaces.at(m_hits.rowAt(*pick, position)).id);
    }
}

void OverviewInteraction::endWindowDrag(bool cancel)
{
    if (m_press && m_press->lifted) {
        KWin::effects->setElevatedWindow(m_press->lifted, false);
        m_press->lifted.clear();
    }
    Layout::Engine &engine = host().changeEngine();
    if (cancel) {
        engine.cancelWindowDrag();
    } else {
        engine.endWindowDrag();
    }
}

void OverviewInteraction::commitReorder()
{
    const int from = m_press->hit.row;
    const int to = m_press->target;
    if (from == to) {
        return;
    }
    Layout::Engine &engine = host().changeEngine();
    engine.focusOutput(m_press->hit.output);
    const Config::Action action {
        QStringLiteral("move-workspace-to-index"), {QString::number(to + 1)}, {{QStringLiteral("reference"), QString::number(from + 1)}}};
    const Layout::ActionResult result = engine.perform(action);
    if (!result.ok) {
        qCWarning(lcKonveyor) << "konveyor: the overview could not move workspace" << from + 1 << "to" << to + 1 << ":" << result.error;
    }
}

}
