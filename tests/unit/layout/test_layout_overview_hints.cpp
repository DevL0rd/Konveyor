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

Config::Bind key(const QString &key, const QString &action)
{
    Config::Bind result;
    result.keyText = key;
    result.resolvedModifiers = Config::BindModifier::Super;
    result.action = Config::Action {action, {}, {}};
    return result;
}

QList<Config::Bind> ownerBinds()
{
    return {
        key(QStringLiteral("Left"), QStringLiteral("focus-column-left")),
        key(QStringLiteral("Down"), QStringLiteral("focus-window-or-workspace-down")),
        key(QStringLiteral("Up"), QStringLiteral("focus-window-or-workspace-up")),
        key(QStringLiteral("Right"), QStringLiteral("focus-column-right")),
        key(QStringLiteral("H"), QStringLiteral("focus-column-left")),
        key(QStringLiteral("L"), QStringLiteral("focus-column-right")),
        key(QStringLiteral("Home"), QStringLiteral("focus-column-first")),
        key(QStringLiteral("End"), QStringLiteral("focus-column-last")),
        key(QStringLiteral("Q"), QStringLiteral("close-window")),
    };
}

FocusReach reachOf(QList<QList<WindowId>> columns, QList<qsizetype> activeTiles, qsizetype activeColumn)
{
    FocusReach reach;
    reach.columns = std::move(columns);
    reach.activeTiles = std::move(activeTiles);
    reach.activeColumn = activeColumn;
    reach.focused = reach.columns.at(activeColumn).at(reach.activeTiles.at(activeColumn));
    return reach;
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

    void arrowKeysReadAsArrows()
    {
        QCOMPARE(hintKeyLabel(key(QStringLiteral("Left"), QStringLiteral("focus-column-left"))), QStringLiteral("Super+\u2190"));
        QCOMPARE(hintKeyLabel(key(QStringLiteral("Down"), QStringLiteral("focus-window-down"))), QStringLiteral("Super+\u2193"));
        QCOMPARE(hintKeyLabel(key(QStringLiteral("End"), QStringLiteral("focus-column-last"))), QStringLiteral("Super+End"));
    }

    void everyReachableWindowGetsTheFirstBindOfItsAction()
    {
        const FocusReach reach = reachOf({{1}, {2, 3, 4}, {5}, {6}, {7}}, {0, 1, 0, 0, 0}, 1);
        const QHash<WindowId, QString> hints = reachHints(ownerBinds(), reach);
        QCOMPARE(hints.value(2), QStringLiteral("Super+\u2191"));
        QCOMPARE(hints.value(4), QStringLiteral("Super+\u2193"));
        QCOMPARE(hints.value(1), QStringLiteral("Super+\u2190"));
        QCOMPARE(hints.value(5), QStringLiteral("Super+\u2192"));
        QCOMPARE(hints.value(7), QStringLiteral("Super+End"));
        QVERIFY(!hints.contains(3));
        QVERIFY(!hints.contains(6));
        QCOMPARE(hints.size(), 5);
    }

    void aWindowReachedTwiceShowsTheShortestLabel()
    {
        const FocusReach reach = reachOf({{1}, {2}, {3}}, {0, 0, 0}, 1);
        const QHash<WindowId, QString> hints = reachHints(ownerBinds(), reach);
        QCOMPARE(hints.value(1), QStringLiteral("Super+\u2190"));
        QCOMPARE(hints.value(3), QStringLiteral("Super+\u2192"));
        QCOMPARE(hints.size(), 2);
    }

    void aColumnIsEnteredAtItsActiveWindow()
    {
        const FocusReach reach = reachOf({{1, 2, 3}, {4}}, {2, 0}, 1);
        QCOMPARE(reachedBy(QStringLiteral("focus-column-left"), reach), std::optional<WindowId>(3));
        QCOMPARE(reachedBy(QStringLiteral("focus-column-first"), reach), std::optional<WindowId>(3));
        QCOMPARE(reachedBy(QStringLiteral("focus-column-last"), reach), std::nullopt);
        QCOMPARE(reachedBy(QStringLiteral("focus-column-right"), reach), std::nullopt);
    }

    void columnsWrapOnlyWhenTheStripWraps()
    {
        FocusReach reach = reachOf({{1}, {2}, {3}}, {0, 0, 0}, 2);
        QCOMPARE(reachedBy(QStringLiteral("focus-column-right"), reach), std::nullopt);
        reach.wrapsColumns = true;
        QCOMPARE(reachedBy(QStringLiteral("focus-column-right"), reach), std::optional<WindowId>(1));
    }

    void theEdgeOfAColumnReachesTheNeighbourWorkspace()
    {
        FocusReach reach = reachOf({{1, 2}}, {0}, 0);
        reach.above = 8;
        reach.below = 9;
        QCOMPARE(reachedBy(QStringLiteral("focus-window-or-workspace-up"), reach), std::optional<WindowId>(8));
        QCOMPARE(reachedBy(QStringLiteral("focus-window-or-workspace-down"), reach), std::optional<WindowId>(2));
        QCOMPARE(reachedBy(QStringLiteral("focus-window-up"), reach), std::nullopt);
        FocusReach empty;
        empty.below = 9;
        QCOMPARE(reachedBy(QStringLiteral("focus-window-or-workspace-down"), empty), std::optional<WindowId>(9));
        QCOMPARE(reachHints(ownerBinds(), empty).size(), 1);
    }

    void unboundActionsAndArgumentBindsGiveNoLabels()
    {
        const FocusReach reach = reachOf({{1}, {2}}, {0, 0}, 0);
        const QList<Config::Bind> binds {bind(QStringLiteral("Right"), QStringLiteral("focus-column-right"), QStringLiteral("2"))};
        QVERIFY(reachHints(binds, reach).isEmpty());
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, reachedBy(QStringLiteral("close-window"), reach));
    }
};

QTEST_APPLESS_MAIN(TestLayoutOverviewHints)
#include "test_layout_overview_hints.moc"
