#include "config/loader.h"
#include "layout/overview/hints.h"

#include <QTest>

using namespace Konveyor;
using namespace Konveyor::Layout;

namespace
{

Config::Bind bind(const QString &key, const QString &action, const QString &argument)
{
    Config::Bind result;
    result.keyText = key;
    result.resolvedModifiers = Config::BindModifier::Super;
    result.action = Config::Action {action, {argument}, {}};
    return result;
}

}

class TestLayoutOverviewHints : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void theAlphabetStartsOnTheHomeRowAndSkipsTakenLetters()
    {
        QCOMPARE(hintAlphabet([](QChar) { return false; }).left(9), QStringLiteral("asdfghjkl"));
        const QString alphabet = hintAlphabet([](QChar letter) { return letter == QLatin1Char('w') || letter == QLatin1Char('s'); });
        QVERIFY(!alphabet.contains(QLatin1Char('w')));
        QVERIFY(alphabet.startsWith(QStringLiteral("adf")));
        QCOMPARE(alphabet.size(), 24);
    }

    void codesStaySingleLettersUntilTheAlphabetRunsOut()
    {
        QCOMPARE(hintCodes(3, QStringLiteral("asd")), (QStringList {QStringLiteral("a"), QStringLiteral("s"), QStringLiteral("d")}));
        const QStringList pairs = hintCodes(4, QStringLiteral("asd"));
        QCOMPARE(pairs, (QStringList {QStringLiteral("aa"), QStringLiteral("as"), QStringLiteral("ad"), QStringLiteral("sa")}));
        QCOMPARE(hintCodes(0, QString()), QStringList {});
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, hintCodes(2, QString()));
    }

    void windowsAreLetteredRowByRowThenLeftToRight()
    {
        const QRectF output(0, 0, 1920, 1080);
        const QList<HintTarget> targets {
            {3, output, 1, QRectF(0, 1200, 100, 100)},
            {2, output, 0, QRectF(900, 20, 100, 100)},
            {1, output, 0, QRectF(10, 20, 100, 100)},
            {4, QRectF(1920, 0, 1920, 1080), 0, QRectF(0, 0, 100, 100)},
        };
        const QHash<WindowId, QString> hints = windowHints(targets, QStringLiteral("asdf"));
        QCOMPARE(hints.value(1), QStringLiteral("a"));
        QCOMPARE(hints.value(2), QStringLiteral("s"));
        QCOMPARE(hints.value(3), QStringLiteral("d"));
        QCOMPARE(hints.value(4), QStringLiteral("f"));
    }

    void workspaceShortcutsComeFromTheFocusWorkspaceBinds()
    {
        const QList<Config::Bind> binds {
            bind(QStringLiteral("2"), QStringLiteral("focus-workspace"), QStringLiteral("2")),
            bind(QStringLiteral("M"), QStringLiteral("focus-workspace"), QStringLiteral("mail")),
            bind(QStringLiteral("3"), QStringLiteral("move-column-to-workspace"), QStringLiteral("3")),
        };
        QCOMPARE(workspaceShortcut(binds, 1, QString()), std::optional<QString>(QStringLiteral("Super+2")));
        QCOMPARE(workspaceShortcut(binds, 0, QStringLiteral("mail")), std::optional<QString>(QStringLiteral("Super+M")));
        QCOMPARE(workspaceShortcut(binds, 2, QString()), std::nullopt);
        QVERIFY(focusesWorkspace(binds.first().action, 1, QString()));
        QVERIFY(!focusesWorkspace(binds.first().action, 0, QString()));
    }
};

QTEST_APPLESS_MAIN(TestLayoutOverviewHints)
#include "test_layout_overview_hints.moc"
