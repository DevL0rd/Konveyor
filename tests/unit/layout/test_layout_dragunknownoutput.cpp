#include "helpers.h"

using namespace LayoutTest;

namespace
{

const QString Primary = QStringLiteral("DP-1");
const QString Unknown = QStringLiteral("HDMI-9");

}

class TestLayoutDragUnknownOutput : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void pullingAWindowOutOnAnUnknownOutputKeepsTheDragOnTheRealOne()
    {
        Fixture fixture;
        const Layout::WindowId a = fixture.add(QStringLiteral("a"));
        fixture.add(QStringLiteral("b"));
        QVERIFY(fixture.engine().beginWindowDrag(a, fixture.frame(a).center(), Layout::WindowDragOptions {}));
        fixture.engine().updateWindowDrag(fixture.frame(a).center() + QPointF(600, 0), Unknown);
        QCOMPARE(fixture.engine().movingWindow(), std::optional(a));
        fixture.engine().updateWindowDrag(QPointF(800, 500), Unknown);
        QCOMPARE(fixture.engine().movingWindow(), std::optional(a));
        fixture.endDragAndSettle();
        QVERIFY(!fixture.engine().movingWindow().has_value());
        QCOMPARE(fixture.state(a).output, Primary);
        VERIFY_INVARIANTS(fixture);
    }

    void aMovingWindowDraggedOverAnUnknownOutputStaysOnItsOutput()
    {
        Fixture fixture;
        fixture.addOutput(QStringLiteral("DP-2"), QRectF(1920, 0, 1920, 1080));
        const Layout::WindowId a = fixture.add(QStringLiteral("a"));
        QVERIFY(fixture.engine().beginWindowDrag(a, fixture.frame(a).center(), Layout::WindowDragOptions {}));
        fixture.engine().updateWindowDrag(fixture.frame(a).center() + QPointF(600, 0), Primary);
        QCOMPARE(fixture.engine().movingWindow(), std::optional(a));
        fixture.engine().updateWindowDrag(QPointF(2500, 400), Unknown);
        fixture.engine().updateWindowDrag(QPointF(2600, 400), QStringLiteral("DP-2"));
        fixture.endDragAndSettle();
        QCOMPARE(fixture.state(a).output, QStringLiteral("DP-2"));
        VERIFY_INVARIANTS(fixture);
    }

    void aCanvasDragOverAnUnknownOutputKeepsTheLastRealOne()
    {
        Fixture fixture;
        const Layout::WindowId a = fixture.add(QStringLiteral("a"));
        fixture.add(QStringLiteral("b"));
        QVERIFY(fixture.engine().beginWindowDrag(a, fixture.frame(a).center(), Layout::WindowDragOptions {true}));
        fixture.engine().updateWindowDrag(QPointF(900, 500), Unknown);
        fixture.engine().setWindowDragWorkspace(fixture.state(a).workspace);
        fixture.engine().cancelWindowDrag();
        fixture.settle();
        QCOMPARE(fixture.state(a).output, Primary);
        VERIFY_INVARIANTS(fixture);
    }

    void togglingFloatingOfAWindowAlreadyFloatingDuringTheDragChangesNothing()
    {
        Fixture fixture;
        const Layout::WindowId a = fixture.add(QStringLiteral("a"));
        fixture.perform(QStringLiteral("toggle-window-floating"));
        QVERIFY(fixture.state(a).isFloating);
        QVERIFY(fixture.engine().beginWindowDrag(a, fixture.frame(a).center(), Layout::WindowDragOptions {}));
        QVERIFY(fixture.engine().toggleWindowDragFloating());
        QVERIFY(fixture.engine().toggleWindowDragFloating());
        fixture.endDragAndSettle();
        VERIFY_INVARIANTS(fixture);
    }
};

QTEST_MAIN(TestLayoutDragUnknownOutput)

#include "test_layout_dragunknownoutput.moc"
