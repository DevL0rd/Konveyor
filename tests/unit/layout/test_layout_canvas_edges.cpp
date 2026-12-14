#include "canvasrig.h"

#include <QTest>

#include <stdexcept>

using namespace CanvasRig;

namespace
{

bool near(double a, double b)
{
    return std::abs(a - b) < 1e-6;
}

}

class TestLayoutCanvasEdges : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void aTileAreaWithoutWidthIsRejectedEvenWhenItHasHeight()
    {
        WorkspaceStack stack = makeStack();
        stack.tileArea = QRectF(0, 0, 0, 500);
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, rowStride(stack));
        stack.tileArea = QRectF(0, 0, 500, 0);
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, rowStride(stack));
    }

    void anActiveRowBeyondTheWorkspacesStillRestsCentredOnTheTileArea()
    {
        const WorkspaceStack beyond = makeStack(QStringLiteral("DP-1"), QPointF(), 3, 5);
        const WorkspaceStack first = makeStack(QStringLiteral("DP-1"), QPointF(), 3, 1);
        const QPointF camera = restCamera(beyond, 1.0, std::nullopt);
        QVERIFY(near(camera.x(), restCamera(first, 1.0, std::nullopt).x()));
        QVERIFY(camera.y() > restCamera(first, 1.0, std::nullopt).y());
    }

    void aFocusedWindowOutsideTheWideActiveRowIsIgnored()
    {
        const WorkspaceStack stack = makeWide();
        const QPointF unfocused = restCamera(stack, 1.0, std::nullopt);
        QCOMPARE(restCamera(stack, 1.0, WindowId(424242)), unfocused);
        QVERIFY(!near(restCamera(stack, 1.0, WindowId(299)).x(), unfocused.x()));
    }

    void revealCentresAWindowThatIsBiggerThanTheRegion()
    {
        const WorkspaceStack stack = makeStack();
        const CanvasView view = canvasView(stack, alignedCamera(stack, 1), 1.0);
        const QRectF wide = canvasRect(stack, 1, QRectF(-2000, 100, 6000, 300));
        const QPointF camera = revealCamera(stack, view, wide, 50);
        const QRectF screen = toScreen(stack, canvasView(stack, camera, 1.0), wide);
        const QRectF region = stack.workArea.adjusted(50, 50, -50, -50);
        QVERIFY(near(screen.center().x(), region.center().x()));
        const QRectF tall = canvasRect(stack, 1, QRectF(100, -2000, 300, 6000));
        const QPointF raised = revealCamera(stack, view, tall, 50);
        const QRectF tallScreen = toScreen(stack, canvasView(stack, raised, 1.0), tall);
        QVERIFY(near(tallScreen.center().y(), region.center().y()));
    }

    void aRevealMarginThatLeavesNoWidthIsRejected()
    {
        WorkspaceStack stack = makeStack();
        stack.workArea = QRectF(0, 0, 100, 1040);
        const CanvasView view = canvasView(stack, alignedCamera(stack, 1), 1.0);
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, revealCamera(stack, view, QRectF(0, 0, 10, 10), 50));
    }
};

QTEST_APPLESS_MAIN(TestLayoutCanvasEdges)
#include "test_layout_canvas_edges.moc"
