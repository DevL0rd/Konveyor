#include "canvasrig.h"
#include "layout/overview/minimapgeometry.h"

#include <QTest>

#include <stdexcept>

using namespace CanvasRig;

namespace
{

const QString First = QStringLiteral("DP-1");
const QString Second = QStringLiteral("DP-2");

}

class TestLayoutMinimapEdges : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void aFocusedOutputWithoutWorkspacesAndNothingElseToShowFailsLoudly()
    {
        WorkspaceStack empty = makeStack(First);
        empty.workspaces.clear();
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, layoutMinimap({empty}, First, MinimapLook {}));
    }

    void anOutputWithoutWorkspacesIsLeftOutWhileTheOthersStillShow()
    {
        WorkspaceStack empty = makeStack(First);
        empty.workspaces.clear();
        const MinimapLayout layout = layoutMinimap({empty, makeStack(Second, QPointF(1920, 0))}, First, MinimapLook {});
        QVERIFY(!layout.windows.isEmpty());
        for (const MinimapWindow &window : layout.windows) {
            QCOMPARE(window.output, Second);
        }
    }

    void aMissingFocusOutputFailsLoudly()
    {
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, layoutMinimap({makeStack(First)}, Second, MinimapLook {}));
    }

    void outputsAboveEachOtherAreNotPushedSideways()
    {
        const QList<WorkspaceStack> stacks {makeStack(First), makeStack(Second, QPointF(0, 1080))};
        const MinimapLayout stacked = layoutMinimap(stacks, First, MinimapLook {});
        const MinimapLayout single = layoutMinimap({makeStack(First)}, First, MinimapLook {});
        QVERIFY(std::abs(stacked.frame.width() - single.frame.width()) < 1e-6);
        QVERIFY(stacked.frame.height() > single.frame.height());
    }

    void sideBySideOutputsAreSpreadApartSoTheirRowsNeverOverlap()
    {
        const QList<WorkspaceStack> stacks {makeStack(First), makeStack(Second, QPointF(500, 0))};
        const MinimapLayout layout = layoutMinimap(stacks, First, MinimapLook {});
        const MinimapLayout single = layoutMinimap({makeStack(First)}, First, MinimapLook {});
        QVERIFY(layout.frame.width() > single.frame.width() * 1.5);
    }

    void theRowsShownFollowTheWorkspaceMode()
    {
        const WorkspaceStack stack = makeStack(First, QPointF(), 5, 1);
        QCOMPARE(minimapRows(stack, Konveyor::Config::MinimapWorkspaces::Current), std::make_pair(0, 0));
        QCOMPARE(minimapRows(stack, Konveyor::Config::MinimapWorkspaces::Adjacent), std::make_pair(0, 1));
        QCOMPARE(minimapRows(stack, Konveyor::Config::MinimapWorkspaces::All), std::make_pair(0, 4));
    }
};

QTEST_APPLESS_MAIN(TestLayoutMinimapEdges)
#include "test_layout_minimap_edges.moc"
