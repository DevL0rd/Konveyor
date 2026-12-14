#include "dragrow.h"

using namespace LayoutTest;

class TestLayoutDragWindowGone : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void aCanvasDropOnAWorkspaceOfAnotherOutputMovesNothing()
    {
        Fixture fixture;
        fixture.addOutput(QStringLiteral("DP-2"), QRectF(1920, 0, 1920, 1080));
        const Layout::WindowId a = fixture.add(QStringLiteral("a"));
        const Layout::WindowId b = fixture.add(QStringLiteral("b"));
        fixture.perform(QStringLiteral("move-window-to-monitor-right"));
        const QString homeOfB = fixture.state(b).output;
        QVERIFY(beginAndDropOnForeignWorkspace(fixture, a, b));
        QCOMPARE(fixture.state(b).output, homeOfB);
        VERIFY_INVARIANTS(fixture);
    }

    void removingAWindowWhileItIsLiftedEndsTheDrag()
    {
        Fixture fixture;
        const Layout::WindowId a = fixture.add(QStringLiteral("a"));
        fixture.add(QStringLiteral("b"));
        QVERIFY(fixture.engine().beginWindowDrag(a, fixture.frame(a).center(), Layout::WindowDragOptions {}));
        fixture.engine().updateWindowDrag(fixture.frame(a).center() + QPointF(600, 0), Primary);
        QCOMPARE(fixture.engine().movingWindow(), std::optional(a));
        fixture.remove(a);
        fixture.engine().updateWindowDrag(QPointF(900, 500), Primary);
        QVERIFY(!fixture.engine().movingWindow().has_value());
        VERIFY_INVARIANTS(fixture);
    }

    void removingAWindowBeforeItDetachesEndsTheDrag()
    {
        Fixture fixture;
        const Layout::WindowId a = fixture.add(QStringLiteral("a"));
        fixture.add(QStringLiteral("b"));
        QVERIFY(fixture.engine().beginWindowDrag(a, fixture.frame(a).center(), Layout::WindowDragOptions {}));
        fixture.remove(a);
        fixture.engine().updateWindowDrag(fixture.engine().windowStates().constFirst().targetFrame.center() + QPointF(900, 0), Primary);
        fixture.endDragAndSettle();
        QVERIFY(!fixture.engine().movingWindow().has_value());
        VERIFY_INVARIANTS(fixture);
    }

private:
    static bool beginAndDropOnForeignWorkspace(Fixture &fixture, Layout::WindowId dragged, Layout::WindowId other)
    {
        if (!fixture.engine().beginWindowDrag(dragged, fixture.frame(dragged).center(), Layout::WindowDragOptions {true})) {
            return false;
        }
        fixture.engine().updateWindowDrag(QPointF(900, 500), Primary);
        fixture.engine().setWindowDragWorkspace(fixture.state(other).workspace);
        fixture.engine().endWindowDrag();
        fixture.settle();
        return true;
    }
};

QTEST_MAIN(TestLayoutDragWindowGone)

#include "test_layout_dragwindowgone.moc"
