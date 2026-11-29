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
    void everyWindowOfEveryOutputFitsInsideTheMiniatureAtTheBottomRight()
    {
        const QList<WorkspaceStack> stacks = twoOutputs();
        const MinimapLayout layout = layoutMinimap(stacks, First, zoomLimits(stacks, First), MinimapLook {0.2, 16});
        const QRectF workArea = stacks.first().workArea;
        QVERIFY(within(workArea, layout.rect));
        QVERIFY(std::abs(layout.rect.right() - (workArea.right() - 16)) < 1e-6);
        QVERIFY(std::abs(layout.rect.bottom() - (workArea.bottom() - 16)) < 1e-6);
        QCOMPARE(layout.windows.size(), 5 + 6);
        for (const MinimapWindow &window : layout.windows) {
            QVERIFY2(within(layout.rect, window.mini), qPrintable(QString::number(window.id)));
        }
    }

    void theMiniatureIsFittedToTheContentAspect()
    {
        const QList<WorkspaceStack> stacks = twoOutputs();
        const MinimapLayout layout = layoutMinimap(stacks, First, zoomLimits(stacks, First), MinimapLook {0.2, 16});
        const QRectF workArea = stacks.first().workArea;
        QVERIFY(layout.rect.height() <= 0.2 * workArea.height() + 1e-6);
        QVERIFY(layout.rect.width() <= workArea.width() - 32 + 1e-6);
        const bool fullHeight = std::abs(layout.rect.height() - 0.2 * workArea.height()) < 1e-6;
        const bool fullWidth = std::abs(layout.rect.width() - (workArea.width() - 32)) < 1e-6;
        QVERIFY(fullHeight || fullWidth);
        QVERIFY(std::abs(layout.rect.width() / layout.rect.height() - layout.frame.width() / layout.frame.height()) < 1e-6);
    }

    void aWindowLandsWhereTheZoomFloorWouldPaintIt()
    {
        const QList<WorkspaceStack> stacks {makeStack(First)};
        const ZoomLimits limits = zoomLimits(stacks, First);
        const MinimapLayout layout = layoutMinimap(stacks, First, limits, MinimapLook {});
        const WorkspaceStack &stack = stacks.first();
        const CanvasView view = canvasView(stack, fitCamera(stack, limits.floor), limits.floor);
        const QRectF expected = toScreen(stack, view, canvasRect(stack, 1, stack.workspaces.at(1).windows.at(2).frame));
        QVERIFY(std::abs(windowOf(layout, 203).world.left() - expected.left()) < 1e-6);
        QVERIFY(std::abs(windowOf(layout, 203).world.top() - expected.top()) < 1e-6);
        QVERIFY(std::abs(windowOf(layout, 203).mini.width() - expected.width() * layout.scale) < 1e-6);
    }

    void aScrolledOffColumnIsInsideTheFrame()
    {
        const QList<WorkspaceStack> stacks {makeWide(First)};
        const MinimapLayout layout = layoutMinimap(stacks, First, zoomLimits(stacks, First), MinimapLook {});
        const MinimapWindow &spilled = windowOf(layout, 299);
        QVERIFY(within(layout.rect, spilled.mini));
        QVERIFY(layout.frame.right() >= spilled.world.right() - 1e-6);
    }

    void everyRowOfAManyRowStackIsFramedWithNoEmptyBandAboveOrBelow()
    {
        WorkspaceStack stack = makeStack(First, QPointF(), 6, 2);
        stack.workspaces[5].windows.append(window(601, QRectF(Gap, Gap, 800, 600)));
        const QList<WorkspaceStack> stacks {stack};
        const MinimapLayout layout = layoutMinimap(stacks, First, zoomLimits(stacks, First), MinimapLook {});
        QVERIFY(within(layout.rect, windowOf(layout, 601).mini));
        QVERIFY(within(layout.rect, windowOf(layout, 101).mini));
        const double edge = Gap * 2 * layout.scale * zoomLimits(stacks, First).floor + 1e-6;
        QVERIFY(windowOf(layout, 101).mini.top() - layout.rect.top() <= edge);
        QCOMPARE(layout.separators.size(), 5);
        QVERIFY(layout.separators.last().y1() < layout.rect.bottom());
    }

    void outputsKeepTheirRealRelativePosition()
    {
        const QList<WorkspaceStack> stacks = twoOutputs();
        const MinimapLayout layout = layoutMinimap(stacks, First, zoomLimits(stacks, First), MinimapLook {});
        QVERIFY(windowOf(layout, 101).mini.right() < layout.toMini(stacks.last().geometry).left());
        QVERIFY(windowOf(layout, 299).mini.left() > layout.toMini(stacks.first().geometry).right());
        QVERIFY(within(layout.toMini(stacks.last().geometry), windowOf(layout, 299).mini));
    }

    void separatorsRunBetweenTheRowsOfTheMiniature()
    {
        const QList<WorkspaceStack> stacks {makeStack(First)};
        const MinimapLayout layout = layoutMinimap(stacks, First, zoomLimits(stacks, First), MinimapLook {});
        QCOMPARE(layout.separators.size(), stacks.first().workspaces.size() - 1);
        const QLineF &line = layout.separators.first();
        QCOMPARE(line.y1(), line.y2());
        QVERIFY(line.y1() > windowOf(layout, 101).mini.bottom());
        QVERIFY(line.y1() < windowOf(layout, 201).mini.top());
    }

    void aMissingOutputFailsLoudly()
    {
        const QList<WorkspaceStack> stacks {makeStack(First)};
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, layoutMinimap(stacks, Second, zoomLimits(stacks, First), MinimapLook {}));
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
