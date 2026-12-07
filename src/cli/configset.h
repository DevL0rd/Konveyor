#pragma once

#include <QStringList>

class QTextStream;

namespace Konveyor::Cli
{

int runConfigSet(const QStringList &arguments, QTextStream &out, QTextStream &err);

}
