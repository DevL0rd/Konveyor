#include "canvasrig.h"
#include "layout/overview/look.h"

#include <QTest>

#include <cmath>
#include <stdexcept>

using namespace CanvasRig;

namespace
{

bool near(double a, double b, double epsilon = 1e-9)
{
    return std::abs(a - b) < epsilon;
}

const ZoomLimits Limits {0.5, 0.4, 0.2};

double uOverview()
{
    return std::log(Limits.overview);
}

double uFloor()
{
    return std::log(Limits.floor);
}

}

class TestLayoutOverviewLook : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void everyRampIsZeroAtTheDesktop()
    {
        const LookRamps ramps = lookRamps(0.0, 0.0, Limits);
        QCOMPARE(ramps.backdrop, 0.0);
        QCOMPARE(ramps.windows, 0.0);
        QCOMPARE(ramps.labels, 0.0);
        QCOMPARE(ramps.ambient, 0.0);
        QCOMPARE(ramps.depth, 0.0);
    }

    void everyRampIsOneAtTheOverviewLevel()
    {
        const LookRamps ramps = lookRamps(1.0, uOverview(), Limits);
        QCOMPARE(ramps.backdrop, 1.0);
        QCOMPARE(ramps.windows, 1.0);
        QCOMPARE(ramps.labels, 1.0);
        QCOMPARE(ramps.ambient, 1.0);
        QCOMPARE(ramps.depth, 0.0);
    }

    void rampsRiseInTheDesignOrder()
    {
        const LookRamps ramps = lookRamps(0.5, uOverview() * 0.5, Limits);
        QVERIFY(ramps.backdrop > ramps.windows);
        QVERIFY(ramps.windows > ramps.ambient);
        QVERIFY(ramps.ambient > ramps.labels);
        QVERIFY(ramps.backdrop > 0.0 && ramps.backdrop < 1.0);
    }

    void rampsNeverDecreaseAsTGrows()
    {
        double last = -1.0;
        for (int i = 0; i <= 100; ++i) {
            const LookRamps ramps = lookRamps(i / 100.0, uOverview() * i / 100.0, Limits);
            const double sum = ramps.backdrop + ramps.windows + ramps.labels + ramps.ambient;
            QVERIFY(sum >= last);
            last = sum;
        }
    }

    void depthRunsFromTheOverviewLevelToTheFloor()
    {
        QCOMPARE(lookRamps(1.0, uOverview(), Limits).depth, 0.0);
        QVERIFY(near(lookRamps(1.0, (uOverview() + uFloor()) / 2.0, Limits).depth, 0.5));
        QCOMPARE(lookRamps(1.0, uFloor(), Limits).depth, 1.0);
        QCOMPARE(lookRamps(1.0, uFloor() * 2.0, Limits).depth, 1.0);
    }

    void tBeyondTheBandStaysAtOne()
    {
        const LookRamps ramps = lookRamps(3.0, uFloor(), Limits);
        QCOMPARE(ramps.backdrop, 1.0);
        QCOMPARE(ramps.windows, 1.0);
    }

    void nonPositiveLimitsFailLoudly()
    {
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, lookRamps(1.0, 0.0, ZoomLimits {0.0, 0.4, 0.2}));
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, lookRamps(1.0, 0.0, ZoomLimits {0.5, 0.4, -1.0}));
    }

    void theViewRowFollowsTheCamera()
    {
        const WorkspaceStack stack = makeStack();
        for (double row : {0.0, 1.0, 2.0, 1.5}) {
            const CanvasView view = canvasView(stack, alignedCamera(stack, row), 0.5);
            QVERIFY(near(viewRow(stack, view), row));
        }
    }

    void rowsWithinReachDoNotRecede()
    {
        QCOMPARE(rowRecede(1.0, 1.0, 0.5), 0.0);
        QCOMPARE(rowRecede(1.5, 1.0, 0.5), 0.0);
        QCOMPARE(rowRecede(0.5, 1.0, 0.5), 0.0);
    }

    void rowsBeyondReachRecedeSmoothlyUpToOne()
    {
        const double mid = rowRecede(2.25, 1.0, 0.5);
        QVERIFY(mid > 0.0 && mid < 1.0);
        QVERIFY(rowRecede(2.0, 1.0, 0.5) < mid);
        QCOMPARE(rowRecede(3.0, 1.0, 0.5), 1.0);
        QCOMPARE(rowRecede(-1.0, 1.0, 0.5), 1.0);
    }

    void thePanIsZeroAtTheAlignedCamera()
    {
        const WorkspaceStack stack = makeStack();
        const CanvasView view = canvasView(stack, alignedCamera(stack, 1), 0.4);
        QCOMPARE(wallpaperPan(stack, view), QPointF());
    }

    void thePanIsTheScreenSpaceCameraOffset()
    {
        const WorkspaceStack stack = makeStack();
        const QPointF camera = alignedCamera(stack, 1) + QPointF(300, 200);
        const CanvasView view = canvasView(stack, camera, 0.5);
        QCOMPARE(wallpaperPan(stack, view), QPointF(150, 100));
    }

    void theActiveRowIsTheOneThePanMeasuresFrom()
    {
        const WorkspaceStack stack = makeStack();
        const CanvasView view = canvasView(stack, alignedCamera(stack, 0), 1.0);
        QCOMPARE(wallpaperPan(stack, view), QPointF(0, -rowStride(stack)));
    }

    void parallaxIsTheIdentityAtRampZero()
    {
        const WallpaperShift shift = parallaxShift(QPointF(500, -300), QSizeF(1920, 1080), 0.05, 0.0);
        QCOMPARE(shift.scale, 1.0);
        QCOMPARE(shift.offset, QPointF());
    }

    void parallaxIsTheIdentityAtAmountZero()
    {
        const WallpaperShift shift = parallaxShift(QPointF(500, -300), QSizeF(1920, 1080), 0.0, 1.0);
        QCOMPARE(shift.scale, 1.0);
        QCOMPARE(shift.offset, QPointF());
    }

    void parallaxDriftsAgainstThePan()
    {
        const WallpaperShift shift = parallaxShift(QPointF(100, -50), QSizeF(1920, 1080), 0.05, 1.0);
        QVERIFY(shift.offset.x() < 0.0);
        QVERIFY(shift.offset.y() > 0.0);
        QVERIFY(near(shift.scale, 1.05));
    }

    void parallaxNeverExceedsItsMargin()
    {
        const QSizeF output(5120, 1440);
        for (double pan : {-1e6, -5000.0, -400.0, 0.0, 400.0, 5000.0, 1e6}) {
            for (double ramp : {0.2, 0.7, 1.0}) {
                const WallpaperShift shift = parallaxShift(QPointF(pan, -pan), output, 0.06, ramp);
                const double marginX = (shift.scale - 1.0) * output.width() / 2.0;
                const double marginY = (shift.scale - 1.0) * output.height() / 2.0;
                QVERIFY(std::abs(shift.offset.x()) <= marginX);
                QVERIFY(std::abs(shift.offset.y()) <= marginY);
            }
        }
    }

    void parallaxIsLinearForSmallPans()
    {
        const WallpaperShift shift = parallaxShift(QPointF(10, 0), QSizeF(1920, 1080), 0.05, 1.0);
        QVERIFY(std::abs(shift.offset.x() + 0.5) < 0.01);
    }

    void aLiftedRectGrowsAboutItsCentre()
    {
        const QRectF rect(100, 200, 400, 300);
        const QRectF lifted = liftedRect(rect, 0.1);
        QCOMPARE(lifted.center(), rect.center());
        QVERIFY(near(lifted.width(), 440));
        QVERIFY(near(lifted.height(), 330));
        QCOMPARE(liftedRect(rect, 0.0), rect);
    }

    void overflowMatchesTheHandComputedContentRect()
    {
        const WorkspaceStack stack = makeWide(QStringLiteral("DP-1"));
        const CanvasView view = canvasView(stack, restCamera(stack, 0.5, std::nullopt), 0.5);
        const QRectF content = toScreen(stack, view, contentBounds(stack));
        const QMarginsF margins = overflow(stack, view);
        QVERIFY(near(margins.right(), std::max(0.0, content.right() - stack.workArea.right())));
        QVERIFY(near(margins.left(), std::max(0.0, stack.workArea.left() - content.left())));
        QVERIFY(near(margins.top(), std::max(0.0, stack.workArea.top() - content.top())));
        QVERIFY(near(margins.bottom(), std::max(0.0, content.bottom() - stack.workArea.bottom())));
        QVERIFY(margins.right() > 0.0);
    }

    void overflowIsExactForAKnownView()
    {
        const WorkspaceStack stack = makeStack();
        const QRectF bounds = contentBounds(stack);
        const CanvasView view = canvasView(stack, QPointF(960, 540), 1.0);
        const QMarginsF margins = overflow(stack, view);
        const QRectF content(stack.geometry.topLeft() + view.centre + (bounds.topLeft() - view.camera), bounds.size());
        QVERIFY(near(margins.left(), std::max(0.0, stack.workArea.left() - content.left())));
        QVERIFY(near(margins.bottom(), std::max(0.0, content.bottom() - stack.workArea.bottom())));
        QVERIFY(near(margins.top(), 0.0));
        QVERIFY(near(margins.bottom(), 3088.0 - 1040.0));
    }

    void nothingOverflowsWhenTheContentFits()
    {
        const WorkspaceStack stack = makeStack();
        const double zoom = fitZoom(stack);
        const CanvasView view = canvasView(stack, fitCamera(stack, zoom), zoom);
        const QMarginsF margins = overflow(stack, view);
        QVERIFY(margins.left() < 1e-6 && margins.right() < 1e-6 && margins.top() < 1e-6 && margins.bottom() < 1e-6);
    }

    void theNearestWindowStartsFirst()
    {
        QCOMPARE(cascadeDelay(QPointF(10, 10), QPointF(10, 10), 500, 0.25), 0.0);
        QVERIFY(near(cascadeDelay(QPointF(500, 0), QPointF(0, 0), 500, 0.25), 0.25));
        QVERIFY(near(cascadeDelay(QPointF(250, 0), QPointF(0, 0), 500, 0.4), 0.2));
    }

    void theCascadeDelayNeverExceedsTheSpread()
    {
        QVERIFY(near(cascadeDelay(QPointF(5000, 0), QPointF(0, 0), 500, 0.3), 0.3));
        QCOMPARE(cascadeDelay(QPointF(5, 5), QPointF(0, 0), 0.0, 0.3), 0.0);
    }

    void aSpreadOfOneOrMoreFailsLoudly()
    {
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, cascadeDelay(QPointF(), QPointF(), 1, 1.0));
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, cascadeOffsetWeight(0.5, 0.0, -0.1));
    }

    void theCascadeWeightIsZeroAtBothEnds()
    {
        for (double delay : {0.0, 0.1, 0.25}) {
            QCOMPARE(cascadeOffsetWeight(0.0, delay, 0.25), 0.0);
            QVERIFY(near(cascadeOffsetWeight(1.0, delay, 0.25), 0.0));
        }
    }

    void aLaterWindowTrailsTheUniformMotion()
    {
        QVERIFY(cascadeOffsetWeight(0.4, 0.25, 0.25) < cascadeOffsetWeight(0.4, 0.0, 0.25));
        QVERIFY(cascadeOffsetWeight(0.4, 0.25, 0.25) < 0.0);
    }

    void aLeadingWindowRunsAheadOfTheUniformMotion() { QVERIFY(cascadeOffsetWeight(0.3, 0.0, 0.25) > 0.0); }

    void zeroSpreadMovesEveryWindowUniformlyOnlyThroughTheEase()
    {
        const double weight = cascadeOffsetWeight(0.5, 0.0, 0.0);
        QVERIFY(near(weight, 0.0));
    }
};

QTEST_APPLESS_MAIN(TestLayoutOverviewLook)
#include "test_layout_overview_look.moc"
