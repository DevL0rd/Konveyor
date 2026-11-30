#include "layout/overview/hints.h"

#include "config/loader.h"
#include "layout/common/sizechange.h"

#include <algorithm>
#include <stdexcept>
#include <tuple>

namespace Konveyor::Layout
{

namespace
{

const QString HintOrder = QStringLiteral("asdfghjklqwertyuiopzxcvbnm");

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
        return reference->index == static_cast<quint64>(row + 1);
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
    return Config::bindKeyLabel(*found);
}

}
