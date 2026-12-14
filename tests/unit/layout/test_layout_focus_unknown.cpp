#include "helpers.h"

using namespace LayoutTest;

class TestLayoutFocusUnknown : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void focusingAWindowTheLayoutDoesNotKnowChangesNothing()
    {
        Fixture fixture;
        const Layout::WindowId a = fixture.add(QStringLiteral("a"));
        const Layout::WindowId b = fixture.add(QStringLiteral("b"));
        QCOMPARE(fixture.focused(), std::optional(b));
        const QRectF before = fixture.frame(a);
        fixture.engine().focusWindow(9999);
        fixture.settle();
        QCOMPARE(fixture.focused(), std::optional(b));
        QCOMPARE(fixture.frame(a), before);
        VERIFY_INVARIANTS(fixture);
    }

    void aNativeSizeForAnUnknownWindowIsIgnored()
    {
        Fixture fixture;
        const Layout::WindowId a = fixture.add(QStringLiteral("a"));
        const QRectF before = fixture.frame(a);
        fixture.engine().setWindowNativeSize(9999, QSizeF(800, 600));
        fixture.settle();
        QCOMPARE(fixture.frame(a), before);
        QVERIFY(!fixture.engine().hasWindow(9999));
        VERIFY_INVARIANTS(fixture);
    }
};

QTEST_MAIN(TestLayoutFocusUnknown)

#include "test_layout_focus_unknown.moc"
