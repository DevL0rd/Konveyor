#include "layout/common/edgehover.h"

#include <QTest>

using namespace Konveyor;
using Layout::HoverSide;
using Monitors = Config::EdgeSwitchMonitorEdges;

namespace
{

const QRectF Output(100, 50, 1000, 800);
constexpr double Corner = 40;

std::optional<HoverSide> sideAt(QPointF pointer, Monitors monitors = Monitors::All)
{
    return Layout::hoverSideAt(pointer, {Output, Output}, {Output}, monitors, Corner);
}

}

class TestLayoutEdgeHoverOutside : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void aPointerOutsideTheOutputHoversNothingOnEveryEdge()
    {
        QCOMPARE(sideAt(QPointF(99.9, 400)), std::nullopt);
        QCOMPARE(sideAt(QPointF(1100, 400)), std::nullopt);
        QCOMPARE(sideAt(QPointF(100, 49.9)), std::nullopt);
        QCOMPARE(sideAt(QPointF(100, 850)), std::nullopt);
    }

    void thePointerInsideTheOutputOnItsEdgesStillHovers()
    {
        QCOMPARE(sideAt(QPointF(100, 400)), HoverSide::Left);
        QCOMPARE(sideAt(QPointF(1099.5, 400)), HoverSide::Right);
        QCOMPARE(sideAt(QPointF(100, 849)), std::nullopt);
        QCOMPARE(sideAt(QPointF(100, 90)), HoverSide::Left);
    }

    void theEdgesOfAnOutputWithoutNeighboursHoverEvenWithTheOuterSetting()
    {
        QCOMPARE(sideAt(QPointF(100, 400), Monitors::Outer), HoverSide::Left);
        QCOMPARE(sideAt(QPointF(1099.5, 400), Monitors::Outer), HoverSide::Right);
    }
};

QTEST_MAIN(TestLayoutEdgeHoverOutside)

#include "test_layout_edgehover_outside.moc"
