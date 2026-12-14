#pragma once

#include <QJsonObject>
#include <QString>

#include <expected>

namespace Konveyor::Settings
{

/// Apply a batch of declarative edits to a config.kdl document.
///
/// The JSON object has a `config` array. Each entry has an `op` field:
///   setValue    { path, args, props }
///   setFlag     { path, enabled }
///   setToggle   { path, enabled }   (writes an `on` or `off` child)
///   setNode     { path, node }
///   setCollection { parent, name, key, nodes }
///       name is a node name, or "*" for all children of parent
///       key is "name", "args.0" or "index"
///   remove      { path }
///
/// Nodes use the same shape as the settings UI:
///   { name, args, props, children }
std::expected<QString, QString> applyConfigOperations(const QString &text, const QJsonObject &batch);

/// Check that every key of the `taskbar` object of a batch exists in the taskbar
/// settings schema and has the type the schema declares. Nothing is written.
std::expected<void, QString> validateTaskbarOperations(const QJsonObject &batch);

/// Write the `taskbar` object of a batch into konveyor/taskbarrc, leaving all
/// keys that are not part of the batch untouched.
std::expected<void, QString> applyTaskbarOperations(const QJsonObject &batch);

}
