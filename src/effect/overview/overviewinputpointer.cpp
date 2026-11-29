#include "overview/overviewinput.h"

#include "config/log.h"

#include <effect/effecthandler.h>
#include <effect/effectwindow.h>
#include <input_event.h>

#include <QGuiApplication>
#include <QLineF>
#include <QStyleHints>

#include <utility>

namespace Konveyor
{

void OverviewInteraction::pointerMoved(const QPointF &position)
{
    if (!m_press) {
        hover(position);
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
    case Mode::ReorderRow:
        reorderTo(position);
        break;
    case Mode::Pan:
        panTo(position);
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
    started.last = position;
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
    case Mode::ReorderRow:
        endReorder(false);
        m_press.reset();
        break;
    case Mode::Pan:
        endPan();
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
    case HitKind::Canvas:
        beginPan(position);
        break;
    case HitKind::Separator:
        beginReorder(position);
        break;
    case HitKind::Chevron:
    case HitKind::Overlay:
        m_press->mode = Mode::Dead;
        break;
    }
}

void OverviewInteraction::beginReorder(const QPointF &position)
{
    m_follow.reset();
    m_press->mode = Mode::ReorderRow;
    m_reorder = RowReorder {m_press->hit.output, m_press->hit.row, m_press->hit.row, position.y()};
    reorderTo(position);
}

void OverviewInteraction::reorderTo(const QPointF &position)
{
    const std::optional<CanvasPick> pick = m_hits.pickOf(m_reorder->output);
    if (!pick) {
        return;
    }
    m_reorder->gap = Layout::gapAt(pick->stack, pick->view, position);
    m_reorder->y = position.y();
    KWin::effects->addRepaintFull();
}

void OverviewInteraction::endReorder(bool cancel)
{
    const std::optional<RowReorder> finished = std::exchange(m_reorder, std::nullopt);
    KWin::effects->addRepaintFull();
    if (cancel || !finished) {
        return;
    }
    const int target = Layout::reorderedRow(finished->row, finished->gap);
    const std::optional<CanvasPick> pick = m_hits.pickOf(finished->output);
    if (!pick || finished->row >= pick->stack.workspaces.size() || target >= pick->stack.workspaces.size()) {
        qCWarning(lcKonveyor) << "konveyor: the workspace row" << finished->row << "on" << finished->output
                              << "is gone, so it is not moved";
        return;
    }
    if (target != finished->row) {
        const QList<Layout::StackWorkspace> &rows = pick->stack.workspaces;
        host().changeEngine().moveWorkspace(finished->output, rows.at(finished->row).index, rows.at(target).index);
    }
}

void OverviewInteraction::beginPan(const QPointF &position)
{
    m_follow.reset();
    m_press->mode = Mode::Pan;
    panTo(position);
}

void OverviewInteraction::panTo(const QPointF &position)
{
    const QPointF delta = position - m_press->last;
    m_press->last = position;
    m_controls.pan(m_press->hit.output, delta);
}

void OverviewInteraction::endPan()
{
    m_controls.releasePan();
}

void OverviewInteraction::beginWindowDrag(const QPointF &position)
{
    const std::optional<CanvasPick> pick = m_hits.pickAt(m_press->start);
    const Layout::WindowId id = m_press->hit.window;
    if (!pick || !host().changeEngine().beginWindowDrag(id, m_hits.engineLocal(*pick, m_press->start), Layout::WindowDragOptions {false})) {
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
    const std::optional<CanvasPick> pick = m_hits.pickAt(position);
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

}
