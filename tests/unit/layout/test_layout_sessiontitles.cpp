#include "sessionhelpers.h"

#include <QJsonArray>

using namespace LayoutTest;

class TestLayoutSessionTitles : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void windowsOfOneAppAreToldApartByTitle()
    {
        Session session(twoBrowserWindows());
        session.open(makeWindow(QStringLiteral("browser"), QStringLiteral("News")), QStringLiteral("News"));
        session.open(makeWindow(QStringLiteral("browser"), QStringLiteral("Mail")), QStringLiteral("Mail"));
        QCOMPARE(session.where(QStringLiteral("Mail")), QStringLiteral("1:0:0"));
        QCOMPARE(session.where(QStringLiteral("News")), QStringLiteral("2:0:0"));
        VERIFY_INVARIANTS(session.fixture);
    }

    void windowsThatGetTheirTitleLaterSwapIntoPlace()
    {
        Session session(twoBrowserWindows());
        const Layout::WindowProperties untitled = makeWindow(QStringLiteral("browser"), QStringLiteral("Browser"));
        session.open(untitled, QStringLiteral("first"));
        session.open(untitled, QStringLiteral("second"));
        QCOMPARE(session.where(QStringLiteral("first")), QStringLiteral("1:0:0"));
        QCOMPARE(session.where(QStringLiteral("second")), QStringLiteral("2:0:0"));

        session.retitle(QStringLiteral("first"), QStringLiteral("browser"), QStringLiteral("News"));
        QCOMPARE(session.where(QStringLiteral("first")), QStringLiteral("2:0:0"));
        QCOMPARE(session.where(QStringLiteral("second")), QStringLiteral("1:0:0"));

        session.retitle(QStringLiteral("second"), QStringLiteral("browser"), QStringLiteral("Mail"));
        session.retitle(QStringLiteral("first"), QStringLiteral("browser"), QStringLiteral("Something new"));
        QCOMPARE(session.where(QStringLiteral("first")), QStringLiteral("2:0:0"));
        QCOMPARE(session.where(QStringLiteral("second")), QStringLiteral("1:0:0"));
        VERIFY_INVARIANTS(session.fixture);
    }

    void aWindowThatGetsItsTitleLaterMovesToAFreePlace()
    {
        Session session(twoBrowserWindows());
        const auto first = session.open(makeWindow(QStringLiteral("browser"), QStringLiteral("Browser")), QStringLiteral("first"));
        session.fixture.engine().activateWindow(first);
        QCOMPARE(session.where(QStringLiteral("first")), QStringLiteral("1:0:0"));
        session.retitle(QStringLiteral("first"), QStringLiteral("browser"), QStringLiteral("News"));
        QCOMPARE(session.where(QStringLiteral("first")), QStringLiteral("2:0:0"));
        QCOMPARE(session.fixture.focused(), std::optional(first));
        session.open(makeWindow(QStringLiteral("browser"), QStringLiteral("Browser")), QStringLiteral("second"));
        QCOMPARE(session.where(QStringLiteral("second")), QStringLiteral("1:0:0"));
        VERIFY_INVARIANTS(session.fixture);
    }

    void aWindowThatClosedLeavesItsPlaceToTheOneWithItsTitle()
    {
        Session session(twoBrowserWindows());
        const Layout::WindowProperties untitled = makeWindow(QStringLiteral("browser"), QStringLiteral("Browser"));
        session.open(untitled, QStringLiteral("first"));
        const auto second = session.open(untitled, QStringLiteral("second"));
        session.fixture.remove(second);
        session.retitle(QStringLiteral("first"), QStringLiteral("browser"), QStringLiteral("News"));
        QCOMPARE(session.where(QStringLiteral("first")), QStringLiteral("2:0:0"));
        VERIFY_INVARIANTS(session.fixture);
    }

    void dialogsAndChildWindowsAreLeftAlone()
    {
        Fixture before;
        const auto parent = before.add(QStringLiteral("a"));
        Layout::WindowProperties dialog = makeWindow(QStringLiteral("a"), QStringLiteral("dialog"));
        dialog.isDialog = true;
        before.addWith(dialog);
        Layout::WindowProperties child = makeWindow(QStringLiteral("a"), QStringLiteral("child"));
        child.parent = parent;
        before.addWith(child);
        before.add();
        const Layout::SavedLayout saved = savedOf(before);
        QCOMPARE(saved.windows.size(), 1);
        QCOMPARE(saved.windows.first().title, QStringLiteral("a"));

        Session session(saved);
        QVERIFY(!restores(session.fixture, 200, dialog));
        child.parent = 1;
        QVERIFY(!restores(session.fixture, 201, child));
        QVERIFY(restoring(session));
    }

    void restoringEndsWithStartup()
    {
        Session session(onTwoWorkspaces());
        const auto a = session.open(QStringLiteral("a"));
        QVERIFY(session.fixture.state(a).isRestored);
        session.fixture.passTime(StartupMs);
        QVERIFY(!restoring(session));
        QVERIFY(!session.fixture.state(a).isRestored);
        const auto b = session.open(QStringLiteral("b"));
        QCOMPARE(session.fixture.state(b).workspaceIndex, 1);
        session.retitle(QStringLiteral("a"), QStringLiteral("a"), QStringLiteral("b"));
        QCOMPARE(session.fixture.state(a).workspaceIndex, 1);
    }

    void brokenEntriesAreSkippedOrRepaired()
    {
        const QJsonObject good {{QStringLiteral("app-id"), QStringLiteral("a")}, {QStringLiteral("workspace"), -4},
            {QStringLiteral("column"), -2}, {QStringLiteral("tile"), -1}, {QStringLiteral("width"), -3.0},
            {QStringLiteral("sizing-mode"), 9}, {QStringLiteral("column-display"), 7},
            {QStringLiteral("saved-floating-size"), QJsonArray {1}}};
        const QJsonObject nameless {{QStringLiteral("title"), QStringLiteral("no app")}};
        const QJsonObject json {{QStringLiteral("windows"), QJsonArray {good, nameless, 3}}};
        const Layout::SavedLayout layout = Layout::savedLayoutFromJson(json);
        QCOMPARE(layout.windows.size(), 1);
        const Layout::SavedWindow &window = layout.windows.first();
        QCOMPARE(window.workspaceIndex, 1);
        QCOMPARE(window.placement.columnIndex, std::size_t(0));
        QCOMPARE(window.placement.tileIndex, std::optional(std::size_t(0)));
        QCOMPARE(window.placement.width, Layout::ColumnWidth());
        QCOMPARE(window.placement.requestedSizingMode, Layout::WindowMode::Normal);
        QVERIFY(!window.placement.columnDisplay);
        QVERIFY(!window.placement.savedFloatingSize);
        QVERIFY(Layout::savedLayoutFromJson({}).windows.isEmpty());
    }

    void everyPlacementFieldSurvivesTheFile()
    {
        Layout::SavedWindow window;
        window.appId = QStringLiteral("a");
        window.title = QStringLiteral("title");
        window.output = QStringLiteral("DP-3");
        window.workspaceIndex = 4;
        window.workspaceName = QStringLiteral("web");
        window.isFocused = true;
        window.placement.isFloating = true;
        window.placement.coversLockedOutput = true;
        window.placement.returnsToFloating = true;
        window.placement.requestedSizingMode = Layout::WindowMode::Maximized;
        window.placement.savedFloatingSize = QSize(640, 480);
        window.placement.savedFloatingPosition = QPointF(12, 34);
        window.placement.columnIndex = 5;
        window.placement.tileIndex = 2;
        window.placement.width = Layout::ColumnWidth::fixed(700);
        window.placement.fillsWidth = true;
        window.placement.columnDisplay = Config::ColumnDisplay::Tabbed;
        window.placement.floatingFrame = QRectF(1, 2, 3, 4);

        const Layout::SavedLayout read = throughJson({{window}});
        QCOMPARE(read.windows.size(), 1);
        const Layout::SavedWindow &copy = read.windows.first();
        QCOMPARE(copy.appId, window.appId);
        QCOMPARE(copy.title, window.title);
        QCOMPARE(copy.output, window.output);
        QCOMPARE(copy.workspaceIndex, window.workspaceIndex);
        QCOMPARE(copy.workspaceName, window.workspaceName);
        QCOMPARE(copy.isFocused, window.isFocused);
        QCOMPARE(copy.placement.isFloating, window.placement.isFloating);
        QCOMPARE(copy.placement.coversLockedOutput, window.placement.coversLockedOutput);
        QCOMPARE(copy.placement.returnsToFloating, window.placement.returnsToFloating);
        QCOMPARE(copy.placement.requestedSizingMode, window.placement.requestedSizingMode);
        QCOMPARE(copy.placement.savedFloatingSize, window.placement.savedFloatingSize);
        QCOMPARE(copy.placement.savedFloatingPosition, window.placement.savedFloatingPosition);
        QCOMPARE(copy.placement.columnIndex, window.placement.columnIndex);
        QCOMPARE(copy.placement.tileIndex, window.placement.tileIndex);
        QCOMPARE(copy.placement.width, window.placement.width);
        QCOMPARE(copy.placement.fillsWidth, window.placement.fillsWidth);
        QCOMPARE(copy.placement.columnDisplay, window.placement.columnDisplay);
        QCOMPARE(copy.placement.floatingFrame, window.placement.floatingFrame);
    }
};

QTEST_GUILESS_MAIN(TestLayoutSessionTitles)
#include "test_layout_sessiontitles.moc"
