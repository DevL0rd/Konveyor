#include "canvasrig.h"
#include "layout/overview/minimapgeometry.h"

#include <QTest>

#include <stdexcept>

using namespace CanvasRig;

namespace
{

const QString First = QStringLiteral("DP-1");
const QString Second = QStringLiteral("DP-2");

bool within(const QRectF &outer, const QRectF &inner)
{
    return outer.adjusted(-1e-6, -1e-6, 1e-6, 1e-6).contains(inner);
}

QList<WorkspaceStack> twoOutputs()
{
    return {makeStack(First), makeWide(Second, QPointF(1920, 0))};
}

const MinimapWindow &windowOf(const MinimapLayout &layout, WindowId id)
{
    for (const MinimapWindow &window : layout.windows) {
        if (window.id == id) {
            return window;
        }
    }
    throw std::out_of_range("window missing from the minimap");
}

}

class TestLayoutMinimapGeometry : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void everyWindowOfTheCurrentWorkspacesFitsInsideTheMiniatureAtTheBottomRight()
    {
        const QList<WorkspaceStack> stacks = twoOutputs();
        const MinimapLayout layout = layoutMinimap(stacks, First, MinimapLook {});
        const QRectF workArea = stacks.first().workArea;
        QVERIFY(within(workArea, layout.rect));
        QVERIFY(std::abs(layout.rect.right() - (workArea.right() - 16)) < 1e-6);
        QVERIFY(std::abs(layout.rect.bottom() - (workArea.bottom() - 16)) < 1e-6);
        QCOMPARE(layout.windows.size(), 4 + 5);
        QCOMPARE(layout.rows.size(), 2);
        QVERIFY(layout.separators.isEmpty());
        for (const MinimapWindow &window : layout.windows) {
            QCOMPARE(window.row, 1);
            QVERIFY2(within(layout.rect, window.mini), qPrintable(QString::number(window.id)));
        }
    }

    void theWorkspacesSettingPicksTheRows()
    {
        const WorkspaceStack stack = makeStack(First, QPointF(), 5, 3);
        QCOMPARE(minimapRows(stack, Konveyor::Config::MinimapWorkspaces::Current), std::pair(2, 2));
        QCOMPARE(minimapRows(stack, Konveyor::Config::MinimapWorkspaces::Adjacent), std::pair(1, 3));
        QCOMPARE(minimapRows(stack, Konveyor::Config::MinimapWorkspaces::All), std::pair(0, 4));
        const WorkspaceStack top = makeStack(First, QPointF(), 3, 1);
        QCOMPARE(minimapRows(top, Konveyor::Config::MinimapWorkspaces::Adjacent), std::pair(0, 1));
        const MinimapLayout all = layoutMinimap({stack}, First, MinimapLook {0.2, 1.0, Konveyor::Config::MinimapWorkspaces::All});
        QCOMPARE(all.rows.size(), 5);
        QCOMPARE(all.separators.size(), 4);
        const MinimapLayout adjacent = layoutMinimap({stack}, First, MinimapLook {0.2, 1.0, Konveyor::Config::MinimapWorkspaces::Adjacent});
        QCOMPARE(adjacent.rows.size(), 3);
        QCOMPARE(adjacent.rows.first().index, 2);
        QCOMPARE(adjacent.separators.size(), 2);
    }

    void aNarrowWorkspaceKeepsTheWindowScale()
    {
        const QList<WorkspaceStack> stacks {makeStack(First)};
        const MinimapLayout layout = layoutMinimap(stacks, First, MinimapLook {0.2, 0.3});
        QCOMPARE(layout.scale, 0.2);
        QVERIFY(layout.rect.width() < 0.3 * stacks.first().workArea.width());
        QVERIFY(std::abs(windowOf(layout, 201).mini.width() - windowOf(layout, 201).world.width() * 0.2) < 1e-6);
    }

    void aWideWorkspaceGrowsToTheMaximumWidthThenShrinksTheScale()
    {
        WorkspaceStack stack = makeStack(First, QPointF(), 1, 1);
        stack.workspaces[0].windows.clear();
        for (int index = 0; index < 20; ++index) {
            stack.workspaces[0].windows.append(window(500 + index, QRectF(Gap + index * 700, Gap, 680, stack.tileArea.height())));
        }
        const MinimapLayout layout = layoutMinimap({stack}, First, MinimapLook {0.2, 0.3});
        QCOMPARE(layout.windows.size(), 20);
        QVERIFY(layout.scale < 0.2);
        QVERIFY(std::abs(layout.rect.width() - 0.3 * stack.workArea.width()) < 1e-6);
        for (const MinimapWindow &window : layout.windows) {
            QVERIFY(within(layout.rect, window.mini));
        }
    }

    void aScrolledOffColumnAndAFloatingWindowAreInsideTheFrame()
    {
        const QList<WorkspaceStack> stacks {makeWide(First)};
        const MinimapLayout layout = layoutMinimap(stacks, First, MinimapLook {});
        QVERIFY(within(layout.rect, windowOf(layout, 299).mini));
        QVERIFY(within(layout.rect, windowOf(layout, 204).mini));
        QVERIFY(layout.frame.right() >= windowOf(layout, 299).world.right() - 1e-6);
    }

    void aTallStackShrinksToFitTheScreenHeight()
    {
        WorkspaceStack stack = makeStack(First, QPointF(), 9, 2);
        const MinimapLayout layout = layoutMinimap({stack}, First, MinimapLook {0.5, 1.0, Konveyor::Config::MinimapWorkspaces::All});
        QVERIFY(layout.rect.height() <= stack.workArea.height() - 32 + 1e-6);
        QVERIFY(layout.rect.top() >= stack.workArea.top() + 16 - 1e-6);
    }

    void outputsKeepTheirRelativePositionWithoutOverlapping()
    {
        const QList<WorkspaceStack> stacks = twoOutputs();
        const MinimapLayout layout = layoutMinimap(stacks, First, MinimapLook {});
        QVERIFY(windowOf(layout, 299).mini.left() > windowOf(layout, 202).mini.right());
        double firstRight = 0;
        for (const MinimapWindow &window : layout.windows) {
            if (window.output == First) {
                firstRight = std::max(firstRight, window.mini.right());
            }
        }
        for (const MinimapWindow &window : layout.windows) {
            if (window.output == Second) {
                QVERIFY(window.mini.left() > firstRight);
            }
        }
    }

    void separatorsRunBetweenTheRowsOfTheMiniature()
    {
        const QList<WorkspaceStack> stacks {makeStack(First)};
        const MinimapLayout layout = layoutMinimap(stacks, First, MinimapLook {0.2, 1.0, Konveyor::Config::MinimapWorkspaces::All});
        QCOMPARE(layout.separators.size(), stacks.first().workspaces.size() - 1);
        const QLineF &line = layout.separators.first();
        QCOMPARE(line.y1(), line.y2());
        QVERIFY(line.y1() > windowOf(layout, 101).mini.bottom());
        QVERIFY(line.y1() < windowOf(layout, 201).mini.top());
        QVERIFY(std::abs(layout.rows.at(1).mini.top() - line.y1()) < 1e-6);
    }

    void aMissingOutputFailsLoudly()
    {
        const QList<WorkspaceStack> stacks {makeStack(First)};
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, layoutMinimap(stacks, Second, MinimapLook {}));
    }

    void theMorphInterpolatesRectsAndFadesTheCopiesOverTheLastFortyPercent()
    {
        const QRectF from(10, 20, 100, 50);
        const QRectF to(0, 0, 1000, 500);
        QCOMPARE(morphRect(from, to, 0), from);
        QCOMPARE(morphRect(from, to, 1), to);
        QCOMPARE(morphRect(from, to, 0.5), QRectF(5, 10, 550, 275));
        QCOMPARE(morphOpacity(0.3), 1.0);
        QCOMPARE(morphOpacity(1.0), 0.0);
        QVERIFY(std::abs(morphOpacity(0.8) - 0.5) < 1e-9);
    }
};

QTEST_APPLESS_MAIN(TestLayoutMinimapGeometry)
#include "test_layout_minimap_geometry.moc"
