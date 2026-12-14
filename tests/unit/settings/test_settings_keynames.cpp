#include "system/keynames.h"

#include <QKeySequence>
#include <QTest>

using Konveyor::Settings::bindKeyName;

class TestSettingsKeyNames : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void anEmptySequenceHasNoName()
    {
        QCOMPARE(bindKeyName(QKeySequence(), QStringLiteral("Super")), QString());
    }

    void plainKeysUseTheirXkbName()
    {
        QCOMPARE(bindKeyName(QKeySequence(Qt::Key_F5), QStringLiteral("Super")), QStringLiteral("F5"));
        QCOMPARE(bindKeyName(QKeySequence(Qt::Key_Return), QStringLiteral("Super")), QStringLiteral("Return"));
    }

    void modifiersComeInTheirFixedOrder()
    {
        const QKeySequence sequence(Qt::ControlModifier | Qt::AltModifier | Qt::ShiftModifier | Qt::Key_F5);
        QCOMPARE(bindKeyName(sequence, QStringLiteral("Super")), QStringLiteral("Ctrl+Alt+Shift+F5"));
    }

    void theModKeyIsWrittenAsModAndComesFirst()
    {
        const QKeySequence sequence(Qt::MetaModifier | Qt::ShiftModifier | Qt::Key_F5);
        QCOMPARE(bindKeyName(sequence, QStringLiteral("Super")), QStringLiteral("Mod+Shift+F5"));
        QCOMPARE(bindKeyName(sequence, QStringLiteral("shift")), QStringLiteral("Mod+Super+F5"));
        QCOMPARE(bindKeyName(sequence, QStringLiteral("Alt")), QStringLiteral("Super+Shift+F5"));
    }
};

QTEST_MAIN(TestSettingsKeyNames)

#include "test_settings_keynames.moc"
