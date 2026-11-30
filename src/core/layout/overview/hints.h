#pragma once

#include "config/types.h"
#include "layout/overview/canvas.h"

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

#include <functional>
#include <optional>

namespace Konveyor::Layout
{

struct HintTarget
{
    WindowId id = 0;
    QRectF output;
    int row = 0;
    QRectF canvas;
};

QString hintAlphabet(const std::function<bool(QChar)> &taken);
QStringList hintCodes(qsizetype count, const QString &alphabet);
QHash<WindowId, QString> windowHints(QList<HintTarget> targets, const QString &alphabet);
std::optional<QString> workspaceShortcut(const QList<Config::Bind> &binds, int row, const QString &name);
bool focusesWorkspace(const Config::Action &action, int row, const QString &name);

}
