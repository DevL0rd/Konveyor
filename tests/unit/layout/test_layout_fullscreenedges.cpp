#include "helpers.h"

using namespace LayoutTest;

class TestLayoutFullscreenEdges : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void leavingFullscreenAfterTheStackItCameFromClosedKeepsTheWindowInItsOwnColumn()
    {
        Fixture fixture;
        const Layout::WindowId top = fixture.add(QStringLiteral("a"));
        const Layout::WindowId bottom = fixture.add(QStringLiteral("b"));
        QVERIFY(fixture.perform(QStringLiteral("consume-or-expel-window-left")).ok);
        QCOMPARE(fixture.state(top).columnIndex, fixture.state(bottom).columnIndex);
        fixture.engine().setWindowFullscreen(bottom, true);
        fixture.settle();
        QVERIFY(fixture.state(bottom).columnIndex != fixture.state(top).columnIndex);
        fixture.engine().removeWindow(top);
        fixture.settle();
        fixture.engine().setWindowFullscreen(bottom, false);
        fixture.settle();
        QVERIFY(fixture.engine().hasWindow(bottom));
        QCOMPARE(fixture.focused(), std::optional(bottom));
        QCOMPARE(fixture.state(bottom).requestedSizingMode, Layout::WindowMode::Normal);
        int columns = 0;
        for (const Layout::WorkspaceState &workspace : fixture.engine().workspaceStates()) {
            if (workspace.id == fixture.state(bottom).workspace) {
                columns = static_cast<int>(workspace.columns.size());
            }
        }
        QCOMPARE(columns, 1);
        VERIFY_INVARIANTS(fixture);
    }

    void leavingFullscreenWhenTheStackItCameFromIsTabbedKeepsTheWindowApart()
    {
        Fixture fixture;
        const Layout::WindowId top = fixture.add(QStringLiteral("a"));
        const Layout::WindowId bottom = fixture.add(QStringLiteral("b"));
        QVERIFY(fixture.perform(QStringLiteral("consume-or-expel-window-left")).ok);
        fixture.engine().setWindowFullscreen(bottom, true);
        fixture.settle();
        fixture.engine().focusWindow(top);
        QVERIFY(fixture.perform(QStringLiteral("toggle-column-tabbed-display")).ok);
        fixture.engine().focusWindow(bottom);
        fixture.engine().setWindowFullscreen(bottom, false);
        fixture.settle();
        QVERIFY(fixture.state(bottom).columnIndex != fixture.state(top).columnIndex);
        QCOMPARE(fixture.state(bottom).requestedSizingMode, Layout::WindowMode::Normal);
        VERIFY_INVARIANTS(fixture);
    }
};

QTEST_GUILESS_MAIN(TestLayoutFullscreenEdges)
#include "test_layout_fullscreenedges.moc"
