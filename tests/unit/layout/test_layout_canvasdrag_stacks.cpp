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

struct Stack
{
    Fixture fixture {narrowColumns()};
    Layout::WindowId first = fixture.add(QStringLiteral("a"));
    Layout::WindowId second = fixture.add(QStringLiteral("b"));
    Layout::WindowId third = fixture.add(QStringLiteral("c"));

    void stackSecondUnderFirst()
    {
        QVERIFY(fixture.perform(QStringLiteral("focus-window"), {}, idProperty(second)).ok);
        QVERIFY(fixture.perform(QStringLiteral("consume-or-expel-window-left")).ok);
        fixture.settle();
    }

    void hold(Layout::WindowId id, QPointF to)
    {
        QVERIFY(fixture.engine().beginWindowDrag(id, fixture.frame(id).center(), Layout::WindowDragOptions {true}));
        fixture.engine().updateWindowDrag(to, Primary);
        fixture.engine().setWindowDragWorkspace(fixture.state(id).workspace);
        fixture.settle();
    }

    void drop(Layout::WindowId id, QPointF to)
    {
        hold(id, to);
        fixture.engine().endWindowDrag();
        fixture.settle();
    }

    bool sharesColumn(Layout::WindowId a, Layout::WindowId b) { return qFuzzyCompare(fixture.frame(a).left(), fixture.frame(b).left()); }

    std::optional<QRectF> dropHint() { return fixture.engine().outputStates().constFirst().dropHint; }
};

}

class TestLayoutCanvasDragStacks : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void theEdgeOfTheNeighbourTouchingTheDraggedTileInItsOwnColumnIsBlocked()
    {
        Stack stack;
        stack.stackSecondUnderFirst();
        QVERIFY(stack.sharesColumn(stack.first, stack.second));
        const QRectF upper = stack.fixture.frame(stack.first);
        const QRectF lower = stack.fixture.frame(stack.second);
        QVERIFY(upper.top() < lower.top());
        stack.hold(stack.second, QPointF(upper.center().x(), upper.bottom() - upper.height() / 20.0));
        QVERIFY(!stack.dropHint().has_value());
        stack.fixture.engine().endWindowDrag();
        stack.fixture.settle();
        QVERIFY(stack.sharesColumn(stack.first, stack.second));
        QCOMPARE(stack.fixture.frame(stack.second), lower);

        stack.hold(stack.first, QPointF(lower.center().x(), lower.top() + lower.height() / 20.0));
        QVERIFY(!stack.dropHint().has_value());
        stack.fixture.engine().cancelWindowDrag();
        stack.fixture.settle();
        QCOMPARE(stack.fixture.frame(stack.first), upper);
    }

    void thePointerOverTheDraggedTileItselfIsBlocked()
    {
        Stack stack;
        stack.stackSecondUnderFirst();
        const QRectF lower = stack.fixture.frame(stack.second);
        stack.hold(stack.second, lower.center());
        QVERIFY(!stack.dropHint().has_value());
        stack.fixture.engine().cancelWindowDrag();
    }

    void aTabbedColumnIsHitOnlyThroughItsShownTab()
    {
        Stack stack;
        stack.stackSecondUnderFirst();
        QVERIFY(stack.fixture.perform(QStringLiteral("toggle-column-tabbed-display")).ok);
        stack.fixture.settle();
        const QRectF shown = stack.fixture.frame(stack.second);
        stack.drop(stack.third, QPointF(shown.center().x(), shown.top() + shown.height() / 20.0));
        QVERIFY(stack.sharesColumn(stack.third, stack.second));
        QVERIFY(stack.sharesColumn(stack.third, stack.first));
    }

    void droppingBeyondTheLastColumnLeavesTheOwnColumnAsAnotherColumn()
    {
        Stack stack;
        stack.stackSecondUnderFirst();
        const QRectF lastColumn = stack.fixture.frame(stack.third);
        stack.drop(stack.second, QPointF(lastColumn.right() + 300, lastColumn.center().y()));
        QVERIFY(!stack.sharesColumn(stack.first, stack.second));
        QVERIFY(stack.fixture.frame(stack.second).left() > stack.fixture.frame(stack.third).left());
    }

    void aWindowDroppedOnAnEmptyWorkspaceRowStartsItsFirstColumn()
    {
        Stack stack;
        const QList<Layout::WorkspaceState> states = stack.fixture.engine().workspaceStates();
        QCOMPARE(states.size(), 2);
        const Layout::WorkspaceId empty = states.constLast().id;
        QVERIFY(stack.fixture.engine().beginWindowDrag(
            stack.third, stack.fixture.frame(stack.third).center(), Layout::WindowDragOptions {true}));
        stack.fixture.engine().updateWindowDrag(QPointF(900, 1200), Primary);
        stack.fixture.engine().setWindowDragWorkspace(empty);
        stack.fixture.settle();
        QVERIFY(stack.dropHint().has_value());
        stack.fixture.engine().endWindowDrag();
        stack.fixture.settle();
        QCOMPARE(stack.fixture.state(stack.third).workspace, empty);
        stack.fixture.engine().releaseCanvasViews();
        stack.fixture.settle();
        Stack reference;
        QVERIFY(reference.fixture.perform(QStringLiteral("move-window-to-workspace-down")).ok);
        reference.fixture.settle();
        QCOMPARE(stack.fixture.frame(stack.third).size(), reference.fixture.frame(reference.third).size());
        QCOMPARE(stack.fixture.frame(stack.third).left(), reference.fixture.frame(reference.third).left());
        VERIFY_INVARIANTS(stack.fixture);
    }
};

QTEST_MAIN(TestLayoutCanvasDragStacks)

#include "test_layout_canvasdrag_stacks.moc"
