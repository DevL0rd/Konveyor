#include "overview/zoomcontroller.h"

#include "config/log.h"

#include <core/output.h>
#include <effect/effecthandler.h>
#include <input_event.h>
#include <workspace.h>

#include <algorithm>
#include <chrono>

namespace Konveyor
{

namespace
{

constexpr int KdeOverviewSwipeFingers = 4;
constexpr double NotchUnits = 120.0;

bool Config::HotCorners::*cornerFlag(KWin::ElectricBorder border)
{
    switch (border) {
    case KWin::ElectricTopLeft:
        return &Config::HotCorners::topLeft;
    case KWin::ElectricTopRight:
        return &Config::HotCorners::topRight;
    case KWin::ElectricBottomLeft:
        return &Config::HotCorners::bottomLeft;
    case KWin::ElectricBottomRight:
        return &Config::HotCorners::bottomRight;
    default:
        return nullptr;
    }
}

Anim::Duration inputNow()
{
    return std::chrono::steady_clock::now().time_since_epoch();
}

Layout::ZoomDevice deviceOf(Layout::GestureDevice device)
{
    return device == Layout::GestureDevice::Touchpad ? Layout::ZoomDevice::TouchpadPinch : Layout::ZoomDevice::TouchscreenPinch;
}

}

Layout::ZoomFocus ZoomController::focusAt(const QPointF &point, const QString &output) const
{
    if (!output.isEmpty()) {
        return {output, point};
    }
    const KWin::LogicalOutput *screen = KWin::workspace()->outputAt(point);
    return {screen ? screen->name() : QString(), point};
}

bool ZoomController::focusRequest(const Command &command)
{
    const std::optional<QString> output
        = command.target ? std::optional<QString>(command.target->output) : host().readEngine().focusedOutput();
    if (!output) {
        qCWarning(lcKonveyor) << "konveyor: the overview request was dropped: there is no focused output";
        return false;
    }
    const QList<Layout::WorkspaceStack> stacks = host().readEngine().workspaceStacks();
    const auto stack = std::ranges::find(stacks, *output, &Layout::WorkspaceStack::output);
    if (stack == stacks.cend()) {
        qCWarning(lcKonveyor) << "konveyor: the overview request was dropped: no workspace stack for output" << *output;
        return false;
    }
    const QPointF cursor = KWin::effects->cursorPos();
    m_focusOutput = stack->output;
    m_model.setFocus({stack->output, stack->geometry.contains(cursor) ? cursor : stack->geometry.center()});
    m_model.setFocusedWindows(Layout::focusedWindows(host().readEngine().workspaceStates()));
    return true;
}

void ZoomController::enqueue(const Command &command)
{
    if (command.kind == Command::Kind::Begin || command.kind == Command::Kind::Wheel) {
        m_focusOutput = command.focus.output;
    }
    const bool sameKind = !m_commands.empty() && m_commands.back().kind == command.kind;
    if (sameKind && command.kind == Command::Kind::Pinch) {
        m_commands.back() = command;
    } else if (sameKind && command.kind == Command::Kind::Pan && m_commands.back().focus.output == command.focus.output) {
        m_commands.back().vector += command.vector;
    } else if (sameKind && command.kind == Command::Kind::Follow && m_commands.back().focus.output == command.focus.output) {
        m_commands.back().vector = command.vector;
    } else {
        m_commands.push_back(command);
    }
    KWin::effects->addRepaintFull();
}

void ZoomController::enqueueScroll(double amount)
{
    if (!m_commands.empty() && m_commands.back().kind == Command::Kind::Scroll) {
        m_commands.back().value += amount;
        return;
    }
    Command command;
    command.kind = Command::Kind::Scroll;
    command.value = amount;
    enqueue(command);
}

void ZoomController::zoomBegin(Layout::GestureDevice device, const QString &output, std::optional<QPointF> focus)
{
    Command command;
    command.kind = Command::Kind::Begin;
    command.device = deviceOf(device);
    command.focus = focusAt(focus.value_or(KWin::effects->cursorPos()), output);
    enqueue(command);
}

void ZoomController::zoomUpdate(double scale, std::optional<QPointF> focus)
{
    Command command;
    command.kind = Command::Kind::Pinch;
    command.value = scale;
    command.focus = focusAt(focus.value_or(KWin::effects->cursorPos()), m_focusOutput);
    enqueue(command);
}

void ZoomController::zoomEnd()
{
    Command command;
    command.kind = Command::Kind::End;
    enqueue(command);
}

void ZoomController::requestOverview(Layout::OverviewRequest request)
{
    if (!m_enabled) {
        qCWarning(lcKonveyor) << "konveyor: an overview request reached the zoom while the overview is off";
        return;
    }
    Command command;
    switch (request) {
    case Layout::OverviewRequest::Open:
        command.kind = Command::Kind::Open;
        break;
    case Layout::OverviewRequest::Close:
        command.kind = Command::Kind::Close;
        break;
    case Layout::OverviewRequest::Toggle:
        command.kind = Command::Kind::Toggle;
        break;
    }
    enqueue(command);
}

QString ZoomController::setPaused(bool paused)
{
    m_pauseDelay.reset();
    m_pauseAt.reset();
    if (std::exchange(m_paused, paused) != paused) {
        KWin::effects->addRepaintFull();
    }
    return QString();
}

QString ZoomController::pauseAfter(Anim::Duration delay)
{
    m_pauseDelay = delay;
    m_pauseAt.reset();
    return {};
}

bool ZoomController::reservesHotCorner(KWin::ElectricBorder border) const
{
    const auto flag = cornerFlag(border);
    if (!flag) {
        return false;
    }
    const Config::Config &config = host().config();
    const auto on = [flag](const Config::HotCorners &corners) { return corners.enabled && corners.*flag; };
    return on(config.gestures.hotCorners) || std::ranges::any_of(config.outputs, [&on](const Config::OutputConfig &output) {
        return output.hotCorners && on(*output.hotCorners);
    });
}

bool ZoomController::borderActivated(KWin::ElectricBorder border)
{
    return m_enabled && m_redirect->borderActivated(border);
}

void ZoomController::openOverviewOn(const Layout::ReturnWorkspace &target, std::optional<Layout::WindowId> window)
{
    if (window && m_selectionSink) {
        m_selectionSink(*window);
    }
    Command command;
    command.kind = Command::Kind::Open;
    command.target = target;
    enqueue(command);
}

void ZoomController::zoomInto(const Layout::ReturnWorkspace &target, std::optional<Layout::WindowId> window)
{
    Command command;
    command.kind = Command::Kind::Close;
    command.target = target;
    command.window = window;
    enqueue(command);
}

void ZoomController::closeToReturn()
{
    requestOverview(Layout::OverviewRequest::Close);
}

void ZoomController::pan(const QString &output, const QPointF &delta)
{
    Command command;
    command.kind = Command::Kind::Pan;
    command.focus.output = output;
    command.vector = delta;
    enqueue(command);
}

void ZoomController::releasePan()
{
    Command command;
    command.kind = Command::Kind::ReleasePan;
    enqueue(command);
}

void ZoomController::follow(const QString &output, const QPointF &camera)
{
    Command command;
    command.kind = Command::Kind::Follow;
    command.focus.output = output;
    command.vector = camera;
    enqueue(command);
}

void ZoomController::zoomStep(int direction, const Layout::ZoomFocus &focus)
{
    Command command;
    command.kind = Command::Kind::Wheel;
    command.value = direction * NotchUnits;
    command.focus = focus;
    command.inputTime = inputNow();
    enqueue(command);
}

bool ZoomController::swipeBegin(int fingers)
{
    if (!m_enabled || fingers != KdeOverviewSwipeFingers || host().gestures.takesTouchpadSwipe(fingers)) {
        return false;
    }
    m_swipeZoom = true;
    Command command;
    command.kind = Command::Kind::Begin;
    command.device = Layout::ZoomDevice::TouchpadScroll;
    command.focus = focusAt(KWin::effects->cursorPos());
    enqueue(command);
    return true;
}

bool ZoomController::swipeUpdate(const QPointF &delta, qint64 timestampMs)
{
    Q_UNUSED(timestampMs)
    if (!m_swipeZoom) {
        return false;
    }
    enqueueScroll(-delta.y());
    return true;
}

bool ZoomController::swipeEnd()
{
    if (!std::exchange(m_swipeZoom, false)) {
        return false;
    }
    Command command;
    command.kind = Command::Kind::End;
    enqueue(command);
    return true;
}

bool ZoomController::axis(const KWin::PointerAxisEvent *event)
{
    if (!m_enabled) {
        m_filter.reset();
        return false;
    }
    const std::optional<ZoomAxis> sample = m_filter.decode(*event);
    if (!sample) {
        return false;
    }
    Command command;
    command.focus = focusAt(sample->position);
    switch (sample->kind) {
    case ZoomAxis::Kind::Notch:
        command.kind = Command::Kind::Wheel;
        command.value = sample->amount;
        command.inputTime = inputNow();
        enqueue(command);
        break;
    case ZoomAxis::Kind::ScrollBegin:
        command.kind = Command::Kind::Begin;
        command.device = Layout::ZoomDevice::TouchpadScroll;
        enqueue(command);
        enqueueScroll(sample->amount);
        break;
    case ZoomAxis::Kind::Scroll:
        enqueueScroll(sample->amount);
        break;
    case ZoomAxis::Kind::ScrollEnd:
        command.kind = Command::Kind::End;
        enqueue(command);
        break;
    }
    return true;
}

}
