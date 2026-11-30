#include "input/shortcutmanager.h"

#include "config/keypositions.h"
#include "config/loader.h"

#include <KGlobalAccel>

#include <QAction>
#include <QDateTime>
#include <QHash>
#include <QKeySequence>

#include <algorithm>

namespace Konveyor
{

namespace
{

Qt::KeyboardModifiers toQtModifiers(Config::BindModifiers modifiers)
{
    Qt::KeyboardModifiers result;
    const QList<std::pair<Config::BindModifier, Qt::KeyboardModifier>> mapping {
        {Config::BindModifier::Ctrl, Qt::ControlModifier},
        {Config::BindModifier::Shift, Qt::ShiftModifier},
        {Config::BindModifier::Alt, Qt::AltModifier},
        {Config::BindModifier::Super, Qt::MetaModifier},
    };
    for (const auto &[bindModifier, qtModifier] : mapping) {
        if (modifiers.testFlag(bindModifier)) {
            result |= qtModifier;
        }
    }
    return result;
}

int shiftedKey(const Config::Bind &bind)
{
    static const QHash<int, int> pairs {{Qt::Key_1, Qt::Key_Exclam}, {Qt::Key_2, Qt::Key_At}, {Qt::Key_3, Qt::Key_NumberSign},
        {Qt::Key_4, Qt::Key_Dollar}, {Qt::Key_5, Qt::Key_Percent}, {Qt::Key_6, Qt::Key_AsciiCircum}, {Qt::Key_7, Qt::Key_Ampersand},
        {Qt::Key_8, Qt::Key_Asterisk}, {Qt::Key_9, Qt::Key_ParenLeft}, {Qt::Key_0, Qt::Key_ParenRight}, {Qt::Key_Minus, Qt::Key_Underscore},
        {Qt::Key_Equal, Qt::Key_Plus}, {Qt::Key_BracketLeft, Qt::Key_BraceLeft}, {Qt::Key_BracketRight, Qt::Key_BraceRight},
        {Qt::Key_Backslash, Qt::Key_Bar}, {Qt::Key_Semicolon, Qt::Key_Colon}, {Qt::Key_Apostrophe, Qt::Key_QuoteDbl},
        {Qt::Key_Comma, Qt::Key_Less}, {Qt::Key_Period, Qt::Key_Greater}, {Qt::Key_Slash, Qt::Key_Question},
        {Qt::Key_QuoteLeft, Qt::Key_AsciiTilde}};
    if (!bind.resolvedModifiers.testFlag(Config::BindModifier::Shift)) {
        return 0;
    }
    return pairs.value(bind.key, 0);
}

QString describe(const Config::Bind &bind)
{
    if (bind.hotkeyOverlayTitle) {
        return *bind.hotkeyOverlayTitle;
    }
    QStringList words {bind.action.name};
    words.append(bind.action.arguments);
    return QStringLiteral("Konveyor: %1").arg(words.join(QLatin1Char(' ')));
}

}

ShortcutManager::ShortcutManager(Handler handler, QObject *parent)
    : QObject(parent)
    , m_handler(std::move(handler))
{ }

ShortcutManager::~ShortcutManager()
{
    unregisterAll();
    ShortcutConflicts::save(ShortcutConflicts::restore(m_released));
}

void ShortcutManager::setBinds(const QList<Config::Bind> &binds)
{
    if (!m_actions.isEmpty() && binds == m_binds) {
        return;
    }
    unregisterAll();
    m_userHeld.clear();
    m_binds = binds;
    QList<QKeySequence> wanted;
    for (const Config::Bind &bind : m_binds) {
        if (registersWithKde(bind)) {
            wanted.append(keySequences(bind));
        }
    }
    m_userHeld = ShortcutConflicts::userHeld(wanted, QStringLiteral("konveyor"));
    ShortcutConflicts::merge(m_released, ShortcutConflicts::load());
    ShortcutConflicts::merge(m_released, ShortcutConflicts::releaseSuperseded());
    ShortcutConflicts::merge(m_released, ShortcutConflicts::takeOver(wanted, QStringLiteral("konveyor")));
    m_released = ShortcutConflicts::restoreUnwanted(m_released, wanted);
    ShortcutConflicts::save(m_released);
    QList<QList<Config::Bind>> groups;
    for (const Config::Bind &bind : m_binds) {
        if (!registersWithKde(bind)) {
            continue;
        }
        const auto sameGroup = [&bind](const QList<Config::Bind> &group) {
            const Config::Bind &first = group.first();
            return first.action == bind.action && first.repeat == bind.repeat && first.cooldownMs == bind.cooldownMs
                && describe(first) == describe(bind);
        };
        const auto found = std::find_if(groups.begin(), groups.end(), sameGroup);
        if (found == groups.end()) {
            groups.append({bind});
        } else {
            found->append(bind);
        }
    }
    for (const QList<Config::Bind> &group : std::as_const(groups)) {
        registerKeyBinds(group);
    }
}

const QList<Config::Bind> &ShortcutManager::binds() const
{
    return m_binds;
}

bool ShortcutManager::triggerPointerBind(
    Config::BindTrigger trigger, Config::BindModifiers modifiers, Config::MouseButton button, Config::ScrollDirection direction)
{
    for (const Config::Bind &bind : m_binds) {
        const bool matchesTrigger = bind.trigger == trigger && bind.resolvedModifiers == modifiers;
        const bool matchesButton = trigger != Config::BindTrigger::MouseButton || bind.mouseButton == button;
        const bool matchesDirection = trigger == Config::BindTrigger::MouseButton || bind.scrollDirection == direction;
        if (matchesTrigger && matchesButton && matchesDirection) {
            invoke(bind);
            return true;
        }
    }
    return false;
}

bool ShortcutManager::triggerKeyPosition(
    quint32 keycode, Config::BindModifiers modifiers, bool repeat, xkb_keymap *keymap, xkb_layout_index_t layout)
{
    for (const Config::Bind &bind : m_binds) {
        if (bind.trigger != Config::BindTrigger::Key || bind.resolvedModifiers != modifiers || !keyMatches(bind, keycode, keymap, layout)
            || heldByUser(bind)) {
            continue;
        }
        if (!repeat || bind.repeat) {
            invoke(bind);
        }
        return true;
    }
    return false;
}

bool ShortcutManager::togglesOverview(quint32 keycode, Config::BindModifiers modifiers, xkb_keymap *keymap, xkb_layout_index_t layout) const
{
    static const QStringList overviewActions {
        QStringLiteral("toggle-overview"), QStringLiteral("open-overview"), QStringLiteral("close-overview")};
    return std::ranges::any_of(m_binds, [&](const Config::Bind &bind) {
        if (bind.trigger != Config::BindTrigger::Key || bind.resolvedModifiers != modifiers
            || !overviewActions.contains(bind.action.name)) {
            return false;
        }
        return typedKeycode(bind, keymap, layout) == keycode;
    });
}

std::optional<Config::Action> ShortcutManager::keyAction(
    quint32 keycode, Config::BindModifiers modifiers, xkb_keymap *keymap, xkb_layout_index_t layout) const
{
    const auto found = std::ranges::find_if(m_binds, [&](const Config::Bind &bind) {
        return bind.trigger == Config::BindTrigger::Key && bind.resolvedModifiers == modifiers
            && (keyMatches(bind, keycode, keymap, layout) || typedKeycode(bind, keymap, layout) == keycode);
    });
    if (found == m_binds.cend()) {
        return std::nullopt;
    }
    return found->action;
}

bool ShortcutManager::registersWithKde(const Config::Bind &bind)
{
    const Config::BindModifiers levels = Config::BindModifier::IsoLevel3Shift | Config::BindModifier::IsoLevel5Shift;
    return bind.trigger == Config::BindTrigger::Key && bind.key != 0 && !(bind.resolvedModifiers & levels);
}

bool ShortcutManager::keyMatches(const Config::Bind &bind, quint32 keycode, xkb_keymap *keymap, xkb_layout_index_t layout)
{
    if (registersWithKde(bind)) {
        return Config::usKeycode(bind.keysym) == keycode && !Config::layoutTypesKeysym(keymap, layout, bind.keysym);
    }
    return typedKeycode(bind, keymap, layout) == keycode;
}

std::optional<quint32> ShortcutManager::typedKeycode(const Config::Bind &bind, xkb_keymap *keymap, xkb_layout_index_t layout)
{
    const std::optional<quint32> typed = Config::keycodeOnLayout(keymap, layout, bind.keysym);
    return typed ? typed : Config::usKeycode(bind.keysym);
}

bool ShortcutManager::heldByUser(const Config::Bind &bind) const
{
    if (!registersWithKde(bind)) {
        return false;
    }
    const QList<QKeySequence> sequences = keySequences(bind);
    return std::ranges::all_of(sequences, [this](const QKeySequence &key) { return m_userHeld.contains(key); });
}

QString ShortcutManager::actionName(const Config::Bind &bind)
{
    return QStringLiteral("konveyor-%1").arg(Config::bindKeyLabel(bind));
}

QList<QKeySequence> ShortcutManager::keySequences(const Config::Bind &bind)
{
    const Qt::KeyboardModifiers modifiers = toQtModifiers(bind.resolvedModifiers);
    QList<QKeySequence> sequences {QKeySequence(QKeyCombination(modifiers, static_cast<Qt::Key>(bind.key)))};
    const int shifted = shiftedKey(bind);
    if (shifted != 0) {
        const Qt::KeyboardModifiers withoutShift = modifiers & ~Qt::ShiftModifier;
        sequences.append(QKeySequence(QKeyCombination(withoutShift, static_cast<Qt::Key>(shifted))));
    }
    return sequences;
}

void ShortcutManager::registerKeyBinds(const QList<Config::Bind> &group)
{
    const Config::Bind &bind = group.first();
    const QString name = actionName(bind);
    if (m_actions.contains(name)) {
        return;
    }
    auto *action = new QAction(this);
    action->setObjectName(name);
    action->setText(describe(bind));
    action->setProperty("componentName", QStringLiteral("konveyor"));
    action->setProperty("componentDisplayName", QStringLiteral("Konveyor"));
    action->setAutoRepeat(bind.repeat);
    connect(action, &QAction::triggered, this, [this, bind] { invoke(bind); });
    QList<QKeySequence> sequences;
    for (const Config::Bind &member : group) {
        for (const QKeySequence &key : keySequences(member)) {
            if (!m_userHeld.contains(key)) {
                sequences.append(key);
            }
        }
    }
    if (sequences.isEmpty()) {
        delete action;
        return;
    }
    KGlobalAccel::self()->setShortcut(action, sequences, KGlobalAccel::NoAutoloading);
    m_actions.insert(name, action);
}

void ShortcutManager::unregisterAll()
{
    for (QAction *action : std::as_const(m_actions)) {
        KGlobalAccel::self()->removeAllShortcuts(action);
        delete action;
    }
    m_actions.clear();
    m_lastTriggered.clear();
}

bool ShortcutManager::isOnCooldown(const QString &name, int cooldownMs)
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const qint64 last = m_lastTriggered.value(name, 0);
    if (last != 0 && now - last < cooldownMs) {
        return true;
    }
    m_lastTriggered.insert(name, now);
    return false;
}

void ShortcutManager::invoke(const Config::Bind &bind)
{
    if (bind.cooldownMs && isOnCooldown(actionName(bind), *bind.cooldownMs)) {
        return;
    }
    m_handler(bind);
}

}
