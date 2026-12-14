#pragma once

#include "kdl/kdl.h"

#include <QHash>
#include <QSet>
#include <QString>
#include <QStringList>

#include <functional>
#include <optional>
#include <stdexcept>

namespace Konveyor::Config
{

struct DecodeError : std::runtime_error
{
    DecodeError(const QString &message, const Kdl::Location &location);

    QString message;
    Kdl::Location location;
};

struct Range
{
    qint64 min = 0;
    qint64 max = 0;
};

inline constexpr Range AnyNumber {-2147483648LL, 2147483647LL};

using NodeHandler = std::function<void(const Kdl::Node &)>;
using ValueHandler = std::function<void(const Kdl::Value &)>;
using NodeTable = QHash<QString, NodeHandler>;
using ValueTable = QHash<QString, ValueHandler>;

[[noreturn]] void failAt(const Kdl::Location &location, const QString &message);
[[noreturn]] void fail(const Kdl::Node &node, const QString &message);

QString quoteName(const QString &name);

void expectNoArguments(const Kdl::Node &node);
void expectNoProperties(const Kdl::Node &node);
void expectNoChildren(const Kdl::Node &node);
void expectOnlyChildren(const Kdl::Node &node);
void expectLeafNode(const Kdl::Node &node);
void expectArgumentLimit(const Kdl::Node &node, int limit);

const Kdl::Value &requiredArgument(const Kdl::Node &node, const QString &name);

double toNumber(const Kdl::Value &value, Range range);
double toPositiveNumber(const Kdl::Value &value, qint64 max);
qint64 toInteger(const Kdl::Value &value, Range range);
QString toText(const Kdl::Value &value);
bool toBoolean(const Kdl::Value &value);
QString toWritten(const Kdl::Value &value);
int toKeyword(const Kdl::Value &value, const QStringList &keywords);

double numberArgument(const Kdl::Node &node, Range range);
double boundedNumberArgument(const Kdl::Node &node, double min, double max);
double positiveNumberArgument(const Kdl::Node &node, qint64 max);
qint64 integerArgument(const Kdl::Node &node, Range range);
QString stringArgument(const Kdl::Node &node);
bool booleanArgument(const Kdl::Node &node);
bool flagArgument(const Kdl::Node &node);
int keywordArgument(const Kdl::Node &node, const QStringList &keywords);

void decodeChildren(const Kdl::Node &node, const NodeTable &table, const QSet<QString> &repeatable = {});
void decodeProperties(const Kdl::Node &node, const ValueTable &table);
void addToggleHandlers(NodeTable &table, bool &on, bool &off);
std::optional<bool> decodeToggle(const Kdl::Node &node, bool on, bool off);

}
