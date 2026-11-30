#include "overview/overviewinput.h"

#include "config/log.h"
#include "layout/overview/hints.h"

#include <effect/effecthandler.h>
#include <input.h>
#include <input_event.h>

#include <algorithm>

namespace Konveyor
{

namespace
{

bool isMeta(Qt::Key key)
{
    return key == Qt::Key_Meta || key == Qt::Key_Super_L || key == Qt::Key_Super_R;
}

std::optional<QChar> letterOf(Qt::Key key)
{
    if (key < Qt::Key_A || key > Qt::Key_Z) {
        return std::nullopt;
    }
    return QChar(u'a' + (key - Qt::Key_A));
}

}

void OverviewInteraction::startHints()
{
    m_hintTimer.setSingleShot(true);
    QObject::connect(&m_hintTimer, &QTimer::timeout, &m_hintTimer, [this] { showHints(); });
}

void OverviewInteraction::metaHeld(bool held)
{
    m_metaHeld = held;
    if (!held || !m_hits.shown()) {
        dropHints();
        return;
    }
    if (!m_hints && !m_hintTimer.isActive()) {
        m_hintTimer.start(std::chrono::milliseconds(host().config().minimap.delayMs));
    }
}

void OverviewInteraction::dropHints()
{
    m_hintTimer.stop();
    m_codes.clear();
    m_typed.clear();
    if (std::exchange(m_hints, std::nullopt)) {
        KWin::effects->addRepaintFull();
    }
}

void OverviewInteraction::showHints()
{
    if (!m_metaHeld || !m_hits.shown()) {
        return;
    }
    if (m_codes.isEmpty()) {
        m_codes = assignHints();
    }
    m_hints = OverviewHints {m_codes, m_typed};
    KWin::effects->addRepaintFull();
}

QHash<Layout::WindowId, QString> OverviewInteraction::assignHints() const
{
    QList<Layout::HintTarget> targets;
    for (const Layout::WorkspaceStack &stack : host().readEngine().workspaceStacks()) {
        const std::optional<CanvasPick> pick = m_hits.pickOf(stack.output);
        if (!pick) {
            continue;
        }
        for (const Layout::CanvasWindow &window : pick->frame.windows) {
            if (window.screen.intersects(stack.workArea)) {
                targets.append(Layout::HintTarget {window.id, stack.geometry, window.row, window.canvas});
            }
        }
    }
    const QString alphabet = Layout::hintAlphabet(host().hintKeyTaken);
    if (alphabet.size() < 2 && targets.size() > alphabet.size()) {
        qCWarning(lcKonveyor) << "konveyor: shortcuts take all but" << alphabet.size() << "hint letters, so the windows get no key hints";
        return {};
    }
    return Layout::windowHints(targets, alphabet);
}

bool OverviewInteraction::hintKey(const KWin::KeyboardKeyEvent &event)
{
    if (event.modifiersRelevantForGlobalShortcuts != Qt::MetaModifier) {
        return false;
    }
    if (const std::optional<Config::Action> action = host().keyAction(event)) {
        if (const std::optional<Layout::ReturnWorkspace> workspace = workspaceOf(*action)) {
            dropHints();
            m_controls.zoomInto(*workspace, std::nullopt);
            return true;
        }
    }
    const std::optional<QChar> letter = letterOf(event.key);
    if (!letter) {
        return false;
    }
    if (m_codes.isEmpty()) {
        m_codes = assignHints();
    }
    const QString typed = m_typed + *letter;
    const Layout::WindowId id = m_codes.key(typed);
    if (m_codes.contains(id) && m_codes.value(id) == typed) {
        dropHints();
        landOnHint(id);
        return true;
    }
    const bool prefix = std::ranges::any_of(m_codes, [&typed](const QString &code) { return code.startsWith(typed); });
    m_typed = prefix ? typed : QString();
    if (m_hints) {
        m_hints->typed = m_typed;
        KWin::effects->addRepaintFull();
    }
    return true;
}

void OverviewInteraction::landOnHint(Layout::WindowId id)
{
    for (const Layout::WorkspaceStack &stack : host().readEngine().workspaceStacks()) {
        const std::optional<CanvasPick> pick = m_hits.pickOf(stack.output);
        if (!pick) {
            continue;
        }
        if (const std::optional<Layout::CanvasWindow> placed = m_hits.placed(*pick, id)) {
            m_controls.zoomInto({stack.output, placed->row}, id);
            return;
        }
    }
    qCWarning(lcKonveyor) << "konveyor: the hinted window" << id << "is on no workspace any more, so its hint does nothing";
}

std::optional<Layout::ReturnWorkspace> OverviewInteraction::workspaceOf(const Config::Action &action) const
{
    QList<Layout::WorkspaceStack> stacks = host().readEngine().workspaceStacks();
    const std::optional<QString> focused = host().readEngine().focusedOutput();
    std::ranges::stable_partition(stacks, [&focused](const Layout::WorkspaceStack &stack) { return stack.output == focused; });
    for (const Layout::WorkspaceStack &stack : stacks) {
        for (int row = 0; row < stack.workspaces.size(); ++row) {
            if (Layout::focusesWorkspace(action, row, stack.workspaces.at(row).name)) {
                return Layout::ReturnWorkspace {stack.output, row};
            }
        }
    }
    return std::nullopt;
}

bool OverviewInteraction::trackMeta(const KWin::KeyboardKeyEvent &event)
{
    if (!isMeta(event.key) || event.state == KWin::KeyboardKeyState::Repeated) {
        return false;
    }
    metaHeld(event.state == KWin::KeyboardKeyState::Pressed);
    return true;
}

void OverviewInteraction::syncMeta()
{
    metaHeld(m_hits.shown() && KWin::input()->keyboardModifiers().testFlag(Qt::MetaModifier));
}

}
