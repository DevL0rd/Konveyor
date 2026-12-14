#include "helpers.h"

using namespace LayoutTest;

namespace
{

const QString Primary = QStringLiteral("DP-1");

Config::Config wrappedColumns(bool wrap)
{
    Config::Config config = linearAnimationConfig(200);
    config.layout.wrapColumns = wrap;
    config.layout.defaultColumnWidth = Config::Proportion {0.4};
    return config;
}

QList<Layout::WindowId> addColumns(Fixture &fixture, int count)
{
    QList<Layout::WindowId> ids;
    for (int i = 0; i < count; ++i) {
        ids.append(fixture.add(QStringLiteral("column")));
    }
    fixture.advanceInSteps(1000);
    return ids;
}

void holdAtLeftEdge(Fixture &fixture, int moves)
{
    for (int move = 0; move < moves; ++move) {
        fixture.passTime(100);
        fixture.engine().dataDragEdgeScroll(Primary, QPointF(5, 500), fixture.elapsed());
        fixture.advance(16);
    }
}

}

class TestLayoutWrapDragScroll : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void aFileDraggedAtTheEdgeOfAWrappingRowKeepsScrollingPastTheLastColumn()
    {
        Fixture fixture(wrappedColumns(true));
        const QList<Layout::WindowId> ids = addColumns(fixture, 4);
        fixture.engine().beginDataDrag();
        holdAtLeftEdge(fixture, 15);
        const QRectF early = fixture.frame(ids.first());
        holdAtLeftEdge(fixture, 60);
        QVERIFY2(fixture.frame(ids.first()) != early, "the wrapping row stopped scrolling at an end");
        fixture.engine().endDataDrag();
        fixture.advanceInSteps(1000);
        VERIFY_INVARIANTS(fixture);
    }

    void aFileDraggedAtTheEdgeOfARowThatDoesNotWrapStopsAtTheFirstColumn()
    {
        Fixture fixture(wrappedColumns(false));
        const QList<Layout::WindowId> ids = addColumns(fixture, 4);
        fixture.engine().beginDataDrag();
        holdAtLeftEdge(fixture, 60);
        const QRectF stopped = fixture.frame(ids.first());
        holdAtLeftEdge(fixture, 30);
        QCOMPARE(fixture.frame(ids.first()), stopped);
        fixture.engine().endDataDrag();
        fixture.advanceInSteps(1000);
        VERIFY_INVARIANTS(fixture);
    }
};

QTEST_GUILESS_MAIN(TestLayoutWrapDragScroll)
#include "test_layout_wrapdragscroll.moc"
