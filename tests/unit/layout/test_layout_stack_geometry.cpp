#include "layout/overview/minimapgeometry.h"

#include <QTest>

using namespace Konveyor::Layout;

namespace
{

const QString Output = QStringLiteral("DP-1");

WorkspaceStack makeStack(int active = 2)
{
    WorkspaceStack stack;
    stack.output = Output;
    stack.geometry = QRectF(0, 0, 1920, 1080);
    stack.workArea = QRectF(0, 0, 1920, 1040);
    stack.heightWithGap = 1000;
    stack.activeIndex = active;
    for (int row = 0; row < 3; ++row) {
        StackWorkspace workspace;
        workspace.id = static_cast<WorkspaceId>(row + 10);
        workspace.index = row + 1;
        workspace.isActive = row == active - 1;
        workspace.isEmpty = row == 2;
        workspace.realOrigin = QPointF(0, (row - (active - 1)) * 1000.0);
        stack.workspaces.append(workspace);
    }
    return stack;
}

bool near(QPointF a, QPointF b)
{
    return qAbs(a.x() - b.x()) < 1e-6 && qAbs(a.y() - b.y()) < 1e-6;
}

}

class TestLayoutStackGeometry : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void metricsGrowTheStrideByTheCardGapWithTheBand()
    {
        const WorkspaceStack stack = makeStack();
        const StackMetrics rest = stackMetrics(stack, 0, {});
        QCOMPARE(rest.stride, 1000.0);
        QCOMPARE(rest.centre, QPointF(960, 540));
        QCOMPARE(rest.rows, 3);
        const StackMetrics full = stackMetrics(stack, 1, OverviewLook {48, 12, 0.4});
        QCOMPARE(full.stride, 1048.0);
        QCOMPARE(full.hg, 1000.0);
    }

    void theAlignedCameraFollowsTheActiveWorkspaceOffset()
    {
        WorkspaceStack stack = makeStack(2);
        QCOMPARE(alignedRow(stack), 1.0);
        QVERIFY(near(alignedCamera(stack), QPointF(960, 1540)));
        stack.workspaces[1].realOrigin = QPointF(0, 250);
        QCOMPARE(alignedRow(stack), 0.75);
        QVERIFY(near(alignedCameraAt(stack, 2), QPointF(960, 2540)));
    }

    void theRestCameraCentresTheActiveCardAtTheFullStride()
    {
        const WorkspaceStack stack = makeStack(2);
        const OverviewLook look {48, 12, 0.4};
        QVERIFY(near(restCamera(stack, look), QPointF(960, 540 + 1048)));
    }

    void theCameraIsClampedToTheFirstAndLastCard()
    {
        const WorkspaceStack stack = makeStack();
        const OverviewLook look {48, 12, 0.4};
        QCOMPARE(clampCamera(stack, look, QPointF(960, -500)).y(), 540.0);
        QCOMPARE(clampCamera(stack, look, QPointF(960, 99999)).y(), 540.0 + 2 * 1048.0);
        QCOMPARE(clampCamera(stack, look, QPointF(960, 1000)).y(), 1000.0);
    }

    void aViewMapsBetweenStackAndGlobalCoordinates()
    {
        const StackView view {QPointF(960, 540), QPointF(960, 1540), 0.5};
        const QPointF global = view.toGlobal(QPointF(960, 1540));
        QVERIFY(near(global, QPointF(960, 540)));
        QVERIFY(near(view.toStack(view.toGlobal(QPointF(123, 4567))), QPointF(123, 4567)));
        const QRectF rect = view.toGlobal(QRectF(960, 1540, 200, 100));
        QCOMPARE(rect.size(), QSizeF(100, 50));
    }

    void viewForUsesTheFrameCameraAndZoom()
    {
        const WorkspaceStack stack = makeStack();
        const StackView view = viewFor(stack, ZoomFrame {-0.5, 0.6, 0.7, QPointF(1, 2)});
        QCOMPARE(view.viewCentre, QPointF(960, 540));
        QCOMPARE(view.camera, QPointF(1, 2));
        QCOMPARE(view.zoom, 0.6);
    }

    void cardsAreLaidOutAtTheStrideAndMarkedByState()
    {
        const WorkspaceStack stack = makeStack(1);
        const OverviewLook look {48, 12, 0.4};
        const StackView view {QPointF(960, 540), alignedCamera(stack), 1.0};
        const StackResult result = computeStack(stack, view, 1.0, look, {});
        QCOMPARE(result.cards.size(), 3);
        QCOMPARE(result.cards.at(0).rect, QRectF(0, 0, 1920, 1080));
        QCOMPARE(result.cards.at(1).rect.top(), 1048.0);
        QVERIFY(result.cards.at(0).isActive);
        QVERIFY(!result.cards.at(1).isActive);
        QVERIFY(result.cards.at(2).isEmpty);
        QCOMPARE(result.cards.at(0).radius, 12.0);
        QCOMPARE(result.cards.at(0).dim, 0.4);
        QVERIFY(result.cards.at(1).visible);
        QVERIFY(!result.cards.at(2).visible);
    }

    void theBandScalesRadiusDimAndOutline()
    {
        const WorkspaceStack stack = makeStack(1);
        const OverviewLook look {48, 12, 0.4};
        const StackView view {QPointF(960, 540), alignedCamera(stack), 1.0};
        const StackResult half = computeStack(stack, view, 0.5, look, {});
        QCOMPARE(half.cards.at(0).radius, 6.0);
        QCOMPARE(half.cards.at(0).dim, 0.2);
        QCOMPARE(half.cards.at(0).outline, 0.5);
        QCOMPARE(half.cards.at(1).rect.top(), 1024.0);
    }

    void windowsArePlacedInsideTheirCardAndUnframedOnesAreListed()
    {
        WorkspaceStack stack = makeStack(1);
        stack.workspaces[0].windows = {1, 2};
        stack.workspaces[1].windows = {3};
        stack.workspaces[1].realOrigin = QPointF(0, 1000);
        const OverviewLook look {0, 12, 0.4};
        const StackView view {QPointF(960, 540), alignedCamera(stack), 1.0};
        WindowFrames frames;
        frames.insert(1, QRectF(100, 100, 400, 300));
        frames.insert(3, QRectF(100, 1010, 400, 300));
        const StackResult result = computeStack(stack, view, 1.0, look, frames);
        QCOMPARE(result.unframed, (QList<WindowId> {2}));
        QCOMPARE(result.windows.size(), 2);
        QCOMPARE(result.windows.at(0).painted, QRectF(100, 100, 400, 300));
        QVERIFY(result.windows.at(0).visible);
        QCOMPARE(result.windows.at(1).row, 1);
        QCOMPARE(result.windows.at(1).painted, QRectF(100, 1010, 400, 300));
        QVERIFY(result.windows.at(1).visible);
        QCOMPARE(result.windows.at(1).clip, result.cards.at(1).rect);
    }

    void aWindowOutsideTheOutputIsNotVisible()
    {
        WorkspaceStack stack = makeStack(1);
        stack.workspaces[1].windows = {3};
        stack.workspaces[1].realOrigin = QPointF(0, 1000);
        const StackView view {QPointF(960, 540), alignedCamera(stack), 1.0};
        WindowFrames frames;
        frames.insert(3, QRectF(100, 1200, 400, 300));
        const StackResult result = computeStack(stack, view, 0.0, {}, frames);
        QCOMPARE(result.windows.size(), 1);
        QVERIFY(!result.windows.at(0).visible);
    }

    void aZoomedViewScalesWindowsAndReportsTheirOffset()
    {
        WorkspaceStack stack = makeStack(1);
        stack.workspaces[0].windows = {1};
        const StackView view {QPointF(960, 540), alignedCamera(stack), 0.5};
        WindowFrames frames;
        frames.insert(1, QRectF(960, 540, 400, 300));
        const StackResult result = computeStack(stack, view, 1.0, {}, frames);
        const PlacedWindow &placed = result.windows.at(0);
        QCOMPARE(placed.scale, 0.5);
        QCOMPARE(placed.painted, QRectF(960, 540, 200, 150));
        QVERIFY(near(placed.offset, placed.painted.topLeft() - QPointF(960, 540)));
    }

    void hitTestingFindsTheCardAndTheNearestRow()
    {
        const WorkspaceStack stack = makeStack(1);
        const OverviewLook look {48, 12, 0.4};
        const StackView view {QPointF(960, 540), alignedCamera(stack), 0.5};
        const StackResult result = computeStack(stack, view, 1.0, look, {});
        const QRectF second = result.cards.at(1).rect;
        QCOMPARE(result.cardAt(second.center()), std::optional<int>(1));
        QCOMPARE(result.cardAt(QPointF(-5000, -5000)), std::nullopt);
        QCOMPARE(result.nearestRow(QPointF(second.center().x(), second.center().y() + 3)), 1);
        QCOMPARE(result.nearestRow(QPointF(0, 99999)), 2);
    }

    void reorderingShiftsTheRowsBetweenSourceAndTarget()
    {
        QCOMPARE(reorderShifts(4, 0, 2), (std::vector<int> {0, -1, -1, 0}));
        QCOMPARE(reorderShifts(4, 3, 1), (std::vector<int> {0, 1, 1, 0}));
        QCOMPARE(reorderShifts(3, 1, 1), (std::vector<int> {0, 0, 0}));
        QCOMPARE(reorderShifts(0, 0, 0), std::vector<int> {});
    }

    void theMinimapSitsBottomRightOfTheWorkAreaWithTheMargin()
    {
        const WorkspaceStack stack = makeStack();
        const OverviewLook look {48, 12, 0.4};
        const MinimapLook minimap;
        const MinimapLayout layout = layoutMinimap(stack, look, minimap);
        QCOMPARE(layout.output, Output);
        QCOMPARE(layout.rect.height(), 0.2 * 1080);
        QCOMPARE(layout.rect.right(), stack.workArea.right() - minimap.margin);
        QCOMPARE(layout.rect.bottom(), stack.workArea.bottom() - minimap.margin);
        QCOMPARE(layout.content, layout.rect.adjusted(8, 8, -8, -8));
        QVERIFY(near(layout.view.viewCentre, layout.content.center()));
        QCOMPARE(layout.view.camera, restCamera(stack, look));
    }

    void theMinimapZoomFitsTheVisibleCardsIntoTheContent()
    {
        const WorkspaceStack stack = makeStack();
        const OverviewLook look {48, 12, 0.4};
        const MinimapLook minimap;
        const MinimapLayout layout = layoutMinimap(stack, look, minimap);
        const double span = 2 * 1048.0 + 1080.0;
        QVERIFY(qAbs(layout.view.zoom * span - layout.content.height()) < 1e-6);
        QVERIFY(qAbs(layout.content.width() - layout.view.zoom * 1920) < 1e-6);
    }

    void morphInterpolatesTheRectAndFadesTheOpacityLate()
    {
        const QRectF from(0, 0, 100, 100);
        const QRectF to(100, 200, 300, 400);
        QCOMPARE(morphRect(from, to, 0), from);
        QCOMPARE(morphRect(from, to, 1), to);
        QCOMPARE(morphRect(from, to, 0.5), QRectF(50, 100, 200, 250));
        QCOMPARE(morphRect(from, to, 7), to);
        QCOMPARE(morphOpacity(0.3), 1.0);
        QCOMPARE(morphOpacity(1.0), 0.0);
        QVERIFY(qAbs(morphOpacity(0.8) - 0.5) < 1e-9);
    }
};

QTEST_APPLESS_MAIN(TestLayoutStackGeometry)
#include "test_layout_stack_geometry.moc"
