#include "layout/overview/hints.h"

#include "config/loader.h"
#include "layout/common/sizechange.h"

#include <algorithm>
#include <array>
#include <stdexcept>
#include <tuple>

namespace Konveyor::Layout
{

namespace
{

constexpr QStringView HintOrder = u"asdfghjklqwertyuiopzxcvbnm";

constexpr std::array<QLatin1StringView, 8> ReachActions {QLatin1StringView("focus-column-left"), QLatin1StringView("focus-column-right"),
    QLatin1StringView("focus-window-or-workspace-up"), QLatin1StringView("focus-window-or-workspace-down"),
    QLatin1StringView("focus-window-up"), QLatin1StringView("focus-window-down"), QLatin1StringView("focus-column-first"),
    QLatin1StringView("focus-column-last")};

std::optional<WindowId> tileOf(const FocusReach &reach, qsizetype column, qsizetype tile)
{
    if (column < 0 || column >= reach.columns.size()) {
        return std::nullopt;
    }
    const QList<WindowId> &tiles = reach.columns.at(column);
    if (tile < 0 || tile >= tiles.size()) {
        return std::nullopt;
    }
    return tiles.at(tile);
}

std::optional<WindowId> columnOf(const FocusReach &reach, qsizetype column)
{
    if (column < 0 || column >= reach.activeTiles.size()) {
        return std::nullopt;
    }
    return tileOf(reach, column, reach.activeTiles.at(column));
}

std::optional<WindowId> sideOf(const FocusReach &reach, bool forward)
{
    const qsizetype count = reach.columns.size();
    const qsizetype next = reach.activeColumn + (forward ? 1 : -1);
    if (next >= 0 && next < count) {
        return columnOf(reach, next);
    }
    if (!reach.wrapsColumns) {
        return std::nullopt;
    }
    return columnOf(reach, forward ? 0 : count - 1);
}

std::optional<WindowId> stepOf(const FocusReach &reach, bool down)
{
    if (reach.activeColumn < 0 || reach.activeColumn >= reach.activeTiles.size()) {
        return std::nullopt;
    }
    return tileOf(reach, reach.activeColumn, reach.activeTiles.at(reach.activeColumn) + (down ? 1 : -1));
}

std::optional<WindowId> targetOf(const QString &action, const FocusReach &reach)
{
    if (action == QLatin1String("focus-column-left")) {
        return sideOf(reach, false);
    }
    if (action == QLatin1String("focus-column-right")) {
        return sideOf(reach, true);
    }
    if (action == QLatin1String("focus-column-first")) {
        return columnOf(reach, 0);
    }
    if (action == QLatin1String("focus-column-last")) {
        return columnOf(reach, reach.columns.size() - 1);
    }
    if (action == QLatin1String("focus-window-up")) {
        return stepOf(reach, false);
    }
    if (action == QLatin1String("focus-window-down")) {
        return stepOf(reach, true);
    }
    if (action == QLatin1String("focus-window-or-workspace-up")) {
        const std::optional<WindowId> step = stepOf(reach, false);
        return step ? step : reach.above;
    }
    if (action == QLatin1String("focus-window-or-workspace-down")) {
        const std::optional<WindowId> step = stepOf(reach, true);
        return step ? step : reach.below;
    }
    throw std::invalid_argument("reachedBy got an action that has no reach: " + action.toStdString());
}

QString arrowOf(const QString &key)
{
    static const QHash<QString, QString> arrows {{QStringLiteral("Left"), QStringLiteral("\u2190")},
        {QStringLiteral("Up"), QStringLiteral("\u2191")}, {QStringLiteral("Right"), QStringLiteral("\u2192")},
        {QStringLiteral("Down"), QStringLiteral("\u2193")}};
    const auto arrow = arrows.constFind(key);
    return arrow == arrows.constEnd() ? key : *arrow;
}

}

QString hintAlphabet(const std::function<bool(QChar)> &taken)
{
    QString alphabet;
    for (const QChar letter : HintOrder) {
        if (!taken(letter)) {
            alphabet.append(letter);
        }
    }
    return alphabet;
}

QStringList hintCodes(qsizetype count, const QString &alphabet)
{
    const qsizetype size = alphabet.size();
    if ((count > 0 && size == 0) || (count > 1 && size == 1)) {
        throw std::invalid_argument("hint codes need more free letters than are left");
    }
    int length = 1;
    for (qsizetype reach = size; reach < count; reach *= size) {
        ++length;
    }
    QStringList codes;
    for (qsizetype index = 0; index < count; ++index) {
        QString code(length, QChar());
        qsizetype rest = index;
        for (int place = length - 1; place >= 0; --place) {
            code[place] = alphabet.at(rest % size);
            rest /= size;
        }
        codes.append(code);
    }
    return codes;
}

QHash<WindowId, QString> windowHints(QList<HintTarget> targets, const QString &alphabet)
{
    std::ranges::sort(targets, {}, [](const HintTarget &target) {
        return std::tuple(target.output.top(), target.output.left(), target.row, target.canvas.left(), target.canvas.top(), target.id);
    });
    const QStringList codes = hintCodes(targets.size(), alphabet);
    QHash<WindowId, QString> hints;
    for (qsizetype index = 0; index < targets.size(); ++index) {
        hints.insert(targets.at(index).id, codes.at(index));
    }
    return hints;
}

bool focusesWorkspace(const Config::Action &action, int row, const QString &name)
{
    if (action.name != QLatin1String("focus-workspace") || action.arguments.isEmpty()) {
        return false;
    }
    const auto reference = parseWorkspaceReference(action.arguments.first());
    if (!reference) {
        return false;
    }
    switch (reference->kind) {
    case Config::WorkspaceReferenceKind::Name:
        return !name.isEmpty() && reference->name == name;
    case Config::WorkspaceReferenceKind::Index:
        return reference->index == static_cast<quint64>(row) + 1;
    case Config::WorkspaceReferenceKind::Id:
        return false;
    }
    Q_UNREACHABLE();
}

std::optional<QString> workspaceShortcut(const QList<Config::Bind> &binds, int row, const QString &name)
{
    const auto found = std::ranges::find_if(binds, [row, &name](const Config::Bind &bind) {
        return bind.trigger == Config::BindTrigger::Key && focusesWorkspace(bind.action, row, name);
    });
    if (found == binds.cend()) {
        return std::nullopt;
    }
    return hintKeyLabel(*found);
}

QString hintKeyLabel(const Config::Bind &bind)
{
    Config::Bind shown = bind;
    shown.keyText = arrowOf(bind.keyText);
    return Config::bindKeyLabel(shown);
}

std::optional<WindowId> reachedBy(const QString &action, const FocusReach &reach)
{
    const std::optional<WindowId> target = targetOf(action, reach);
    if (target == reach.focused) {
        return std::nullopt;
    }
    return target;
}

QHash<WindowId, QString> reachHints(const QList<Config::Bind> &binds, const FocusReach &reach)
{
    QHash<WindowId, QString> hints;
    for (const QLatin1StringView action : ReachActions) {
        const auto bind = std::ranges::find_if(binds, [&action](const Config::Bind &each) {
            return each.trigger == Config::BindTrigger::Key && each.action.name == action && each.action.arguments.isEmpty();
        });
        if (bind == binds.cend()) {
            continue;
        }
        const std::optional<WindowId> target = reachedBy(action, reach);
        if (!target) {
            continue;
        }
        const QString label = hintKeyLabel(*bind);
        const auto held = hints.constFind(*target);
        if (held == hints.constEnd() || label.size() < held->size()) {
            hints.insert(*target, label);
        }
    }
    return hints;
}

}
