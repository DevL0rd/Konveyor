#include "canvasrig.h"

#include <QTest>

#include <cmath>
#include <stdexcept>

using namespace CanvasRig;

namespace
{

bool near(double a, double b, double epsilon = 1e-6)
{
    return std::abs(a - b) < epsilon;
}

bool near(QPointF a, QPointF b, double epsilon = 1e-6)
{
    return std::abs(a.x() - b.x()) < epsilon && std::abs(a.y() - b.y()) < epsilon;
}

bool near(const QRectF &a, const QRectF &b, double epsilon = 1e-6)
{
    return near(a.topLeft(), b.topLeft(), epsilon) && near(QPointF(a.width(), a.height()), QPointF(b.width(), b.height()), epsilon);
}

const CanvasWindow &windowOf(const CanvasFrame &frame, WindowId id)
{
    for (const CanvasWindow &window : frame.windows) {
        if (window.id == id) {
            return window;
        }
    }
    throw std::out_of_range("window missing from the canvas frame");
}

QList<WorkspaceStack> rowsOf(int rows)
{
    return {makeStack(QStringLiteral("DP-1"), QPointF(), rows, 1)};
}

}

class TestLayoutCanvas : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void theRowStrideIsTheTileHeightPlusTheGap()
    {
        const WorkspaceStack stack = makeStack();
        QCOMPARE(rowStride(stack), 1008.0 + Gap);
        QCOMPARE(canvasRect(stack, 2, QRectF(10, 20, 30, 40)), QRectF(10, 20 + 2 * rowStride(stack), 30, 40));
    }

    void anEmptyTileAreaIsRejected()
    {
        WorkspaceStack stack = makeStack();
        stack.tileArea = QRectF();
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, rowStride(stack));
    }

    void atZoomOneTheActiveRowLandsOnItsRealFrames()
    {
        const WorkspaceStack stack = makeStack(QStringLiteral("DP-2"), QPointF(1920, 0));
        const CanvasView view = canvasView(stack, alignedCamera(stack, 1), 1.0);
        const CanvasFrame frame = placeCanvas(stack, view, 0, 1);
        for (const StackWindow &window : stack.workspaces.at(1).windows) {
            const CanvasWindow &placed = windowOf(frame, window.id);
            QVERIFY(near(placed.screen, window.frame.translated(stack.geometry.topLeft())));
        }
    }

    void theIdentityHoldsForEveryRowAndAFractionalSwitch()
    {
        const WorkspaceStack stack = makeStack();
        const CanvasView first = canvasView(stack, alignedCamera(stack, 0), 1.0);
        const CanvasFrame frame = placeCanvas(stack, first, 0, 0);
        QVERIFY(near(windowOf(frame, 101).screen, stack.workspaces.at(0).windows.first().frame));
        const CanvasView half = canvasView(stack, alignedCamera(stack, 0.5), 1.0);
        const CanvasFrame between = placeCanvas(stack, half, 0, 0);
        QVERIFY(near(windowOf(between, 101).screen.topLeft(), QPointF(Gap, Gap - 0.5 * rowStride(stack))));
    }

    void neighbouringRowsAreOneGapApart()
    {
        WorkspaceStack stack = makeStack();
        const CanvasFrame frame = placeCanvas(stack, canvasView(stack, alignedCamera(stack, 1), 1.0), 0, 1);
        const QRectF above = windowOf(frame, 101).canvas;
        const QRectF below = windowOf(frame, 201).canvas;
        QVERIFY(near(below.top() - above.bottom(), Gap));
        const double sideGap = windowOf(frame, 202).canvas.left() - windowOf(frame, 201).canvas.right();
        QVERIFY(near(sideGap, Gap));
    }

    void columnsScrolledOffScreenKeepTheirPositionAndFloatingWindowsAreIncluded()
    {
        const WorkspaceStack stack = makeStack();
        const CanvasFrame frame = placeCanvas(stack, canvasView(stack, alignedCamera(stack, 1), 1.0), 0, 1);
        const CanvasWindow &spilled = windowOf(frame, 203);
        QVERIFY(spilled.canvas.left() >= stack.geometry.right());
        QCOMPARE(spilled.canvas.left(), 1920.0);
        QVERIFY(!spilled.visible);
        QCOMPARE(frame.windows.size(), 5);
        QCOMPARE(frame.windows.last().id, WindowId(204));
        QVERIFY(frame.offscreen.contains(EdgeSide::Right));
        QVERIFY(!frame.offscreen.contains(EdgeSide::Left));
    }

    void floatingWindowsComeLastAndWinTheHitTest()
    {
        const WorkspaceStack stack = makeStack();
        const CanvasFrame frame = placeCanvas(stack, canvasView(stack, alignedCamera(stack, 1), 1.0), 0, 1);
        const CanvasWindow &floating = frame.windows.last();
        QVERIFY(floating.screen.height() == 400);
        QCOMPARE(windowAt(frame, floating.screen.center()), std::optional<WindowId>(floating.id));
        QCOMPARE(windowAt(frame, QPointF(20, 30)), std::optional<WindowId>(201));
        QCOMPARE(windowAt(frame, QPointF(1900, 30)), std::optional<WindowId>(202));
        QVERIFY(!windowAt(frame, QPointF(-50, -50)).has_value());
    }

    void stickyWindowsPaintInTheStickyRowOnce()
    {
        WorkspaceStack stack = makeStack();
        const StackWindow sticky = window(900, QRectF(100, 100, 200, 200), true, true);
        for (StackWorkspace &workspace : stack.workspaces) {
            workspace.windows.append(sticky);
        }
        const CanvasFrame frame = placeCanvas(stack, canvasView(stack, alignedCamera(stack, 1), 1.0), 0, 2);
        int count = 0;
        for (const CanvasWindow &placed : frame.windows) {
            if (placed.id == 900) {
                ++count;
                QCOMPARE(placed.row, 2);
                QCOMPARE(placed.canvas.top(), 100 + 2 * rowStride(stack));
            }
        }
        QCOMPARE(count, 1);
    }

    void zoomLimitsForOneTwoThreeAndManyRows()
    {
        const QString output = QStringLiteral("DP-1");
        const double height = 1040;
        const double stride = rowStride(makeStack());
        const ZoomLimits one = zoomLimits(rowsOf(1), output);
        QVERIFY(near(one.overview, fitZoom(rowsOf(1).first()), 1e-9));
        const ZoomLimits two = zoomLimits(rowsOf(2), output);
        QVERIFY(near(two.overview, height / (2 * stride + Gap), 1e-9));
        const ZoomLimits three = zoomLimits(rowsOf(3), output);
        QVERIFY(near(three.overview, height / (3 * stride + Gap), 1e-9));
        const ZoomLimits twelve = zoomLimits(rowsOf(12), output);
        QVERIFY(near(twelve.overview, height / (3 * stride + Gap), 1e-9));
        QVERIFY(near(twelve.fit, fitZoom(rowsOf(12).first()), 1e-9));
        QVERIFY(near(twelve.floor, twelve.fit / 2, 1e-9));
        QVERIFY(one.overview > three.overview);
        for (const ZoomLimits &limits : {one, two, three, twelve}) {
            QVERIFY(limits.overview >= limits.fit);
            QVERIFY(near(limits.floor, limits.fit / 2, 1e-9));
        }
    }

    void theOverviewLevelIsNeverBelowTheFit()
    {
        WorkspaceStack wide = makeStack();
        wide.geometry = QRectF(0, 0, 5120, 1440);
        wide.workArea = QRectF(0, 0, 5120, 1400);
        wide.tileArea = QRectF(Gap, Gap, 5120 - 2 * Gap, 1400 - 2 * Gap);
        for (StackWorkspace &workspace : wide.workspaces) {
            workspace.windows.clear();
        }
        wide.workspaces.removeLast();
        const ZoomLimits limits = zoomLimits({wide}, wide.output);
        QVERIFY(near(limits.overview, fitZoom(wide), 1e-9));
        QVERIFY(limits.floor < limits.overview);
    }

    void theFloorIsHalfTheSmallestFitOverEveryOutput()
    {
        const QList<WorkspaceStack> stacks {makeStack(QStringLiteral("DP-1")), makeWide(QStringLiteral("DP-2"), QPointF(1920, 0))};
        const ZoomLimits limits = zoomLimits(stacks, QStringLiteral("DP-1"));
        QVERIFY(near(limits.fit, fitZoom(stacks.last()), 1e-9));
        QVERIFY(near(limits.floor, limits.fit / 2, 1e-9));
        QVERIFY(limits.floor < limits.overview);
        QCOMPARE(zoomLimits(stacks, QStringLiteral("DP-2")).floor, limits.floor);
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, zoomLimits(stacks, QStringLiteral("HDMI-1")));
    }

    void atTheFloorEveryWindowOfEveryRowIsOnScreen()
    {
        const WorkspaceStack stack = makeWide();
        const ZoomLimits limits = zoomLimits({stack}, stack.output);
        const QRectF bounds = contentBounds(stack);
        const CanvasView view = canvasView(stack, fitCamera(stack, limits.fit), limits.fit);
        const CanvasFrame frame = placeCanvas(stack, view, 1, 1);
        for (const CanvasWindow &window : frame.windows) {
            QVERIFY2(stack.geometry.adjusted(-1, -1, 1, 1).contains(window.screen), qPrintable(QString::number(window.id)));
        }
        QVERIFY(stack.workArea.adjusted(-1, -1, 1, 1).contains(toScreen(stack, view, bounds)));
    }

    void theRestCameraCentresTheActiveRowAndTheFocusedWindow()
    {
        const WorkspaceStack stack = makeStack();
        const double zoom = zoomLimits({stack}, stack.output).overview;
        const CanvasView view = canvasView(stack, restCamera(stack, zoom, std::nullopt), zoom);
        const QPointF centre = toScreen(stack, view, canvasRect(stack, 1, stack.tileArea)).center();
        QVERIFY(std::abs(centre.y() - stack.workArea.center().y()) < 1e-6);
        const WorkspaceStack wide = makeWide();
        const double wideZoom = zoomLimits({wide}, wide.output).overview;
        const CanvasView focused = canvasView(wide, restCamera(wide, wideZoom, 299), wideZoom);
        const QRectF screen = toScreen(wide, focused, canvasRect(wide, 1, QRectF(9000, Gap, 900, wide.tileArea.height())));
        QVERIFY(std::abs(screen.center().x() - wide.workArea.center().x()) < 1e-6);
    }

    void theRestCameraKeepsContentThatFitsInsideTheView()
    {
        WorkspaceStack stack = makeStack(QStringLiteral("DP-1"), QPointF(), 2, 1);
        const double zoom = zoomLimits({stack}, stack.output).overview;
        const CanvasView view = canvasView(stack, restCamera(stack, zoom, std::nullopt), zoom);
        QVERIFY(stack.workArea.adjusted(-1e-6, -1e-6, 1e-6, 1e-6).contains(toScreen(stack, view, contentBounds(stack))));
    }

    void panBoundsNeverReachFurtherOutThanWhereThePanStarted()
    {
        const WorkspaceStack stack = makeWide();
        const double zoom = 0.5;
        const QRectF bounds = contentBounds(stack);
        const QPointF strict = boundCamera(stack, canvasView(stack, QPointF(bounds.right() + 5000, bounds.center().y()), zoom), 0);
        const QPointF from = strict + QPointF(300, 0);
        const QPointF outward = boundCameraFrom(stack, canvasView(stack, from + QPointF(2000, 0), zoom), 0, from);
        QVERIFY(near(outward.x(), from.x(), 1e-6));
        const QPointF inward = boundCameraFrom(stack, canvasView(stack, from - QPointF(500, 0), zoom), 0, from);
        QVERIFY(near(inward.x(), from.x() - 500, 1e-6));
        const CanvasView far = canvasView(stack, QPointF(bounds.right() + 5000, bounds.center().y()), zoom);
        QVERIFY(near(containCamera(stack, far).x(), far.camera.x(), 1e-6));
        const CanvasView tiny = canvasView(stack, QPointF(bounds.right() + 5000, bounds.bottom() + 5000), 0.05);
        QVERIFY(stack.workArea.adjusted(-1e-6, -1e-6, 1e-6, 1e-6)
                .contains(toScreen(stack, canvasView(stack, containCamera(stack, tiny), 0.05), bounds)));
    }

    void panBoundsKeepContentSmallerThanTheViewInsideIt()
    {
        const WorkspaceStack stack = makeStack();
        const ZoomLimits limits = zoomLimits({stack}, stack.output);
        const QRectF bounds = contentBounds(stack);
        for (const QPointF offset : {QPointF(9000, 0), QPointF(-9000, 0), QPointF(0, 9000), QPointF(0, -9000)}) {
            const CanvasView far = canvasView(stack, bounds.center() + offset, limits.floor);
            const CanvasView bounded = canvasView(stack, boundCamera(stack, far, 0), limits.floor);
            QVERIFY(stack.workArea.adjusted(-1e-6, -1e-6, 1e-6, 1e-6).contains(toScreen(stack, bounded, bounds)));
        }
    }

    void panBoundsKeepTheViewInsideContentBiggerThanIt()
    {
        const WorkspaceStack stack = makeWide();
        const double zoom = 0.5;
        const QRectF bounds = contentBounds(stack);
        const CanvasView far = canvasView(stack, QPointF(bounds.right() + 5000, bounds.center().y()), zoom);
        const QPointF hard = boundCamera(stack, far, 0);
        const CanvasView atEdge = canvasView(stack, hard, zoom);
        QVERIFY(std::abs(toScreen(stack, atEdge, QPointF(bounds.right(), 0)).x() - stack.workArea.right()) < 1e-6);
        const QPointF soft = boundCamera(stack, far, 0.25);
        QVERIFY(soft.x() > hard.x());
        QVERIFY(soft.x() < far.camera.x());
        const CanvasView inside = canvasView(stack, bounds.center(), zoom);
        QVERIFY(near(boundCamera(stack, inside, 0.25), inside.camera));
    }

    void rowAtPicksTheRowUnderThePointAndClamps()
    {
        const WorkspaceStack stack = makeStack();
        const CanvasView view = canvasView(stack, alignedCamera(stack, 1), 0.5);
        QCOMPARE(rowAt(stack, view, stack.geometry.center()), 1);
        QCOMPARE(rowAt(stack, view, QPointF(960, 5)), 0);
        QCOMPARE(rowAt(stack, view, QPointF(960, 1075)), 2);
        QCOMPARE(rowAt(stack, view, QPointF(960, -9000)), 0);
        QCOMPARE(rowAt(stack, view, QPointF(960, 9000)), 2);
    }

    void neighboursMoveWithinTheRowAndAcrossRows()
    {
        const WorkspaceStack stack = makeStack();
        const CanvasFrame frame = placeCanvas(stack, canvasView(stack, alignedCamera(stack, 1), 0.4), 1, 1);
        QCOMPARE(neighbour(frame, 201, Direction::Right), std::optional<WindowId>(204));
        QCOMPARE(neighbour(frame, 202, Direction::Right), std::optional<WindowId>(203));
        QCOMPARE(neighbour(frame, 203, Direction::Left), std::optional<WindowId>(202));
        QCOMPARE(neighbour(frame, 204, Direction::Right), std::optional<WindowId>(202));
        QVERIFY(!neighbour(frame, 201, Direction::Left).has_value());
        QCOMPARE(neighbour(frame, 201, Direction::Up), std::optional<WindowId>(101));
        QVERIFY(!neighbour(frame, 201, Direction::Down).has_value());
        QVERIFY(!neighbour(frame, 999, Direction::Up).has_value());
    }

    void verticalNeighboursSkipEmptyRowsAndPreferTheLargestOverlap()
    {
        WorkspaceStack stack = makeStack(QStringLiteral("DP-1"), QPointF(), 4, 2);
        stack.workspaces[3].windows.append(window(401, QRectF(Gap, Gap, 600, 800)));
        stack.workspaces[3].windows.append(window(402, QRectF(1000, Gap, 600, 800)));
        const CanvasFrame frame = placeCanvas(stack, canvasView(stack, alignedCamera(stack, 1), 0.3), 1, 1);
        QCOMPARE(neighbour(frame, 201, Direction::Down), std::optional<WindowId>(401));
        QCOMPARE(neighbour(frame, 202, Direction::Down), std::optional<WindowId>(402));
        QCOMPARE(neighbour(frame, 203, Direction::Down), std::optional<WindowId>(402));
        QCOMPARE(neighbour(frame, 401, Direction::Up), std::optional<WindowId>(201));
    }

    void revealMovesTheCameraTheSmallestDistanceIntoTheMargin()
    {
        const WorkspaceStack stack = makeStack();
        const CanvasView view = canvasView(stack, alignedCamera(stack, 1), 0.5);
        const QRectF inside = windowOf(placeCanvas(stack, view, 1, 1), 201).canvas;
        QVERIFY(near(revealCamera(stack, view, inside, 50), view.camera));
        const QRectF far = canvasRect(stack, 1, QRectF(3000, 100, 600, 400));
        const QPointF camera = revealCamera(stack, view, far, 50);
        const QRectF screen = toScreen(stack, canvasView(stack, camera, 0.5), far);
        QVERIFY(std::abs(screen.right() - (stack.workArea.right() - 50)) < 1e-6);
        QVERIFY(std::abs(camera.y() - view.camera.y()) < 1e-6);
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, revealCamera(stack, view, far, 600));
    }

    void contentBoundsCoverEveryRowAndEveryWindowWithAGap()
    {
        const WorkspaceStack stack = makeStack();
        const QRectF bounds = contentBounds(stack);
        QCOMPARE(bounds.top(), 0.0);
        QCOMPARE(bounds.bottom(), 2 * rowStride(stack) + 1024.0 + Gap);
        QCOMPARE(bounds.right(), 2856.0 + Gap);
    }

    void theFitCameraCentresTheWholeContentInTheWorkArea()
    {
        const WorkspaceStack stack = makeWide();
        const ZoomLimits limits = zoomLimits({stack}, stack.output);
        const CanvasView view = canvasView(stack, fitCamera(stack, limits.fit), limits.fit);
        const QRectF shown = toScreen(stack, view, contentBounds(stack));
        QVERIFY(stack.workArea.adjusted(-1e-6, -1e-6, 1e-6, 1e-6).contains(shown));
        QVERIFY(near(shown.center().x(), stack.workArea.center().x(), 1e-6));
        QVERIFY(near(shown.center().y(), stack.workArea.center().y(), 1e-6));
    }

    void separatorsSitInTheMiddleOfTheGapBetweenRows()
    {
        const WorkspaceStack stack = makeStack();
        QVERIFY(near(separatorY(stack, 1), rowStride(stack) + stack.tileArea.top() - Gap / 2, 1e-9));
        const CanvasView view = canvasView(stack, alignedCamera(stack, 1), 0.5);
        for (int row = 0; row <= 3; ++row) {
            const QPointF below = toScreen(stack, view, QPointF(400, separatorY(stack, row) + 3));
            QCOMPARE(gapAt(stack, view, below), row);
            QCOMPARE(rowAt(stack, view, below), std::min(row, 2));
        }
        QCOMPARE(gapAt(stack, view, toScreen(stack, view, QPointF(400, -5000))), 0);
        QCOMPARE(gapAt(stack, view, toScreen(stack, view, QPointF(400, 9000))), 3);
    }

    void aDraggedRowLandsInTheGapItIsLetGoIn()
    {
        QCOMPARE(reorderedRow(1, 0), 0);
        QCOMPARE(reorderedRow(1, 1), 1);
        QCOMPARE(reorderedRow(1, 2), 1);
        QCOMPARE(reorderedRow(0, 3), 2);
    }

    void aDraggedWindowIsPlacedLastInItsTargetRow()
    {
        WorkspaceStack stack = makeStack();
        stack.dragged = StackDrag {2, window(900, QRectF(300, 200, 400, 300))};
        const CanvasView view = canvasView(stack, alignedCamera(stack, 1), 0.5);
        const CanvasFrame frame = placeCanvas(stack, view, 1, 1);
        QCOMPARE(frame.windows.last().id, WindowId(900));
        QCOMPARE(frame.windows.last().row, 2);
        QVERIFY(near(frame.windows.last().screen, toScreen(stack, view, canvasRect(stack, 2, QRectF(300, 200, 400, 300)))));
        QCOMPARE(contentBounds(stack), contentBounds(makeStack()));
    }
};

QTEST_APPLESS_MAIN(TestLayoutCanvas)
#include "test_layout_canvas.moc"
