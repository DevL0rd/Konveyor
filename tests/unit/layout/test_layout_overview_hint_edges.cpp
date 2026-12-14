#include "config/loader.h"
#include "layout/overview/hints.h"

#include <QTest>

#include <stdexcept>

using namespace Konveyor;
using namespace Konveyor::Layout;

namespace
{

Config::Action focus(const QStringList &arguments, const QString &name = QStringLiteral("focus-workspace"))
{
    return Config::Action {name, arguments, {}};
}

FocusReach reach(QList<QList<WindowId>> columns, QList<qsizetype> activeTiles, qsizetype activeColumn)
{
    FocusReach result;
    result.columns = std::move(columns);
    result.activeTiles = std::move(activeTiles);
    result.activeColumn = activeColumn;
    return result;
}

}

class TestLayoutOverviewHintEdges : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void aSingleLetterAlphabetCannotLabelTwoWindows()
    {
        QCOMPARE(hintCodes(1, QStringLiteral("a")), QStringList {QStringLiteral("a")});
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, hintCodes(2, QStringLiteral("a")));
    }

    void aWorkspaceReferenceThatDoesNotParseOrIsNotAFocusNeverMatches()
    {
        QVERIFY(!focusesWorkspace(focus({QStringLiteral("300")}), 299, QString()));
        QVERIFY(!focusesWorkspace(focus({QString()}), 0, QString()));
        QVERIFY(!focusesWorkspace(focus({}), 0, QString()));
        QVERIFY(!focusesWorkspace(focus({QStringLiteral("1")}, QStringLiteral("move-column-to-workspace")), 0, QString()));
    }

    void aNamedReferenceNeedsAnEqualNonEmptyName()
    {
        QVERIFY(focusesWorkspace(focus({QStringLiteral("mail")}), 5, QStringLiteral("mail")));
        QVERIFY(!focusesWorkspace(focus({QStringLiteral("mail")}), 5, QStringLiteral("chat")));
        QVERIFY(!focusesWorkspace(focus({QStringLiteral("mail")}), 5, QString()));
        QVERIFY(focusesWorkspace(focus({QStringLiteral("3")}), 2, QStringLiteral("mail")));
    }

    void focusMovesWithoutAMatchingWindowReachNothing()
    {
        const FocusReach outside = reach({{1}}, {0, 0}, 1);
        QCOMPARE(reachedBy(QStringLiteral("focus-window-down"), outside), std::nullopt);
        const FocusReach negative = reach({{1}}, {0}, -1);
        QCOMPARE(reachedBy(QStringLiteral("focus-window-up"), negative), std::nullopt);
        const FocusReach beyond = reach({{1}}, {0}, 4);
        QCOMPARE(reachedBy(QStringLiteral("focus-window-down"), beyond), std::nullopt);
    }

    void aNeighbourColumnWithoutAnActiveTileReachesNothingWhileWrappingStillFindsTheLast()
    {
        const FocusReach missing = reach({{1}, {2}}, {0}, 0);
        QCOMPARE(reachedBy(QStringLiteral("focus-column-right"), missing), std::nullopt);
        FocusReach before = reach({{1}, {2}}, {0, 0}, 0);
        before.wrapsColumns = true;
        QCOMPARE(reachedBy(QStringLiteral("focus-column-left"), before), std::optional<WindowId>(2));
    }
};

QTEST_APPLESS_MAIN(TestLayoutOverviewHintEdges)
#include "test_layout_overview_hint_edges.moc"
