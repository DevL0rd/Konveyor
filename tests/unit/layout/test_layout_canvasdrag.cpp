#include "helpers.h"

using namespace LayoutTest;

namespace
{

const QString Primary = QStringLiteral("DP-1");

Config::Config narrowColumns()
{
    Config::Config config = instantConfig();
    config.layout.defaultColumnWidth = Config::PresetSize(Config::Fixed {400});
    return config;
}

Config::Config animatedNarrowColumns()
{
    Config::Config config = linearAnimationConfig(200);
    config.layout.defaultColumnWidth = Config::PresetSize(Config::Fixed {400});
    return config;
}

struct Row
{
    Fixture fixture;
    Layout::WindowId first = fixture.add(QStringLiteral("a"));
    Layout::WindowId second = fixture.add(QStringLiteral("b"));
    Layout::WindowId third = fixture.add(QStringLiteral("c"));
    Layout::WindowId last = fixture.add(QStringLiteral("d"));

    explicit Row(const Config::Config &config = narrowColumns())
        : fixture(config)
    {
        fixture.settle();
        fixture.advanceInSteps(2000);
    }

    QList<Layout::WindowId> all() const { return {first, second, third, last}; }

    QHash<Layout::WindowId, QRectF> frames()
    {
        QHash<Layout::WindowId, QRectF> result;
        for (const Layout::WindowId id : all()) {
            result.insert(id, fixture.frame(id));
        }
        return result;
    }

    void hold(Layout::WindowId id, QPointF to)
    {
        const QPointF grab = fixture.frame(id).center();
        QVERIFY(fixture.engine().beginWindowDrag(id, grab, Layout::WindowDragOptions {true}));
        fixture.engine().updateWindowDrag(to, Primary);
        fixture.engine().setWindowDragWorkspace(fixture.state(id).workspace);
        fixture.settle();
    }

    void drop(Layout::WindowId id, QPointF to)
    {
        hold(id, to);
        fixture.engine().endWindowDrag();
        fixture.settle();
        fixture.advanceInSteps(2000);
    }

    QHash<Layout::WindowId, QRectF> shown()
    {
        QHash<Layout::WindowId, QRectF> result;
        for (const Layout::WindowId id : all()) {
            result.insert(id, fixture.state(id).renderFrame);
        }
        return result;
    }

    QList<Layout::WindowId> columnOrder()
    {
        QList<Layout::WindowId> order = all();
        std::ranges::sort(order, [this](Layout::WindowId a, Layout::WindowId b) {
            const QRectF left = fixture.frame(a);
            const QRectF right = fixture.frame(b);
            return left.left() != right.left() ? left.left() < right.left() : left.top() < right.top();
        });
        return order;
    }

    bool sharesColumn(Layout::WindowId a, Layout::WindowId b) { return qFuzzyCompare(fixture.frame(a).left(), fixture.frame(b).left()); }

    std::optional<QRectF> dropHint() { return fixture.engine().outputStates().constFirst().dropHint; }
};

}

class TestLayoutCanvasDrag : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void holdingAWindowLeavesEveryOtherWindowWhereItIs()
    {
        Row row;
        const QHash<Layout::WindowId, QRectF> before = row.frames();
        row.hold(row.second, before.value(row.third).center());
        for (const QPointF to : {QPointF(5, 540), QPointF(1900, 100), before.value(row.last).center(), QPointF(700, 1000)}) {
            row.fixture.engine().updateWindowDrag(to, Primary);
            row.fixture.settle();
            for (const Layout::WindowId id : {row.first, row.third, row.last}) {
                QCOMPARE(row.fixture.frame(id), before.value(id));
            }
        }
        row.fixture.engine().cancelWindowDrag();
        row.fixture.settle();
        QCOMPARE(row.frames(), before);
        VERIFY_INVARIANTS(row.fixture);
    }

    void theMiddleOfAWindowDropsAsANewColumnAtTheNearestBoundary()
    {
        Row row;
        const QRectF third = row.fixture.frame(row.third);
        row.hold(row.first, QPointF(third.center().x() + third.width() / 10.0, third.center().y()));
        QVERIFY(row.dropHint().has_value());
        row.fixture.engine().endWindowDrag();
        row.fixture.settle();
        QCOMPARE(row.columnOrder(), (QList<Layout::WindowId> {row.second, row.third, row.first, row.last}));
        QVERIFY(!row.sharesColumn(row.first, row.third));
        VERIFY_INVARIANTS(row.fixture);
    }

    void theTopQuarterStacksAboveAndTheBottomQuarterBelow()
    {
        Row row;
        const QRectF third = row.fixture.frame(row.third);
        row.drop(row.first, QPointF(third.center().x(), third.top() + third.height() / 8.0));
        QVERIFY(row.sharesColumn(row.first, row.third));
        QVERIFY(row.fixture.frame(row.first).top() < row.fixture.frame(row.third).top());
        const QRectF last = row.fixture.frame(row.last);
        row.drop(row.second, QPointF(last.center().x(), last.bottom() - last.height() / 8.0));
        QVERIFY(row.sharesColumn(row.second, row.last));
        QVERIFY(row.fixture.frame(row.second).top() > row.fixture.frame(row.last).top());
        VERIFY_INVARIANTS(row.fixture);
    }

    void aSmallDragInsideItsOwnSlotChangesNothing()
    {
        Row row;
        const QHash<Layout::WindowId, QRectF> before = row.frames();
        const QPointF centre = before.value(row.second).center();
        row.hold(row.second, centre + QPointF(120, 0));
        QVERIFY(!row.dropHint().has_value());
        row.fixture.engine().endWindowDrag();
        row.fixture.settle();
        QCOMPARE(row.frames(), before);
        VERIFY_INVARIANTS(row.fixture);
    }

    void dropsNextToItsOwnColumnChangeNothing()
    {
        Row row;
        const QHash<Layout::WindowId, QRectF> before = row.frames();
        const QRectF first = before.value(row.first);
        const QRectF third = before.value(row.third);
        row.drop(row.second, QPointF(first.right() - 2, first.center().y()));
        QCOMPARE(row.frames(), before);
        row.drop(row.second, QPointF(third.left() + 2, third.center().y()));
        QCOMPARE(row.frames(), before);
        VERIFY_INVARIANTS(row.fixture);
    }

    void aDropKeepsTheViewAndClosesTheGapAfterwards()
    {
        Row row(animatedNarrowColumns());
        const QHash<Layout::WindowId, QRectF> before = row.shown();
        const QRectF third = before.value(row.third);
        row.hold(row.first, QPointF(third.right() - 2, third.center().y()));
        row.fixture.engine().endWindowDrag();
        row.fixture.settle();
        for (const Layout::WindowId id : {row.second, row.third, row.last}) {
            QCOMPARE(row.fixture.state(id).renderFrame, before.value(id));
        }
        row.fixture.advanceInSteps(2000);
        QCOMPARE(row.fixture.frame(row.last), before.value(row.last));
        QCOMPARE(row.fixture.frame(row.second).left(), before.value(row.first).left());
        QCOMPARE(row.fixture.frame(row.third).left(), before.value(row.second).left());
        QCOMPARE(row.fixture.frame(row.first).left(), before.value(row.third).left());
        QCOMPARE(row.fixture.state(row.last).renderFrame, before.value(row.last));
        VERIFY_INVARIANTS(row.fixture);
    }

    void aCanvasDropKeepsTheFocus()
    {
        Row row;
        QVERIFY(row.fixture.perform(QStringLiteral("focus-column-first")).ok);
        row.fixture.settle();
        const QRectF last = row.fixture.frame(row.last);
        row.drop(row.third, QPointF(last.right() - 2, last.center().y()));
        QCOMPARE(row.fixture.focused(), std::optional(row.first));
        QCOMPARE(row.columnOrder(), (QList<Layout::WindowId> {row.first, row.second, row.last, row.third}));
        VERIFY_INVARIANTS(row.fixture);
    }
};

QTEST_GUILESS_MAIN(TestLayoutCanvasDrag)
#include "test_layout_canvasdrag.moc"
