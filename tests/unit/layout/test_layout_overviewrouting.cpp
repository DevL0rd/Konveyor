#include "helpers.h"

using namespace LayoutTest;

namespace
{

struct Calls
{
    QList<Layout::OverviewRequest> requests;
    QList<Layout::WindowId> focusRequests;

    Layout::Hooks hooks()
    {
        Layout::Hooks result;
        result.requestOverview = [this](Layout::OverviewRequest request) { requests.append(request); };
        result.focusWindow = [this](Layout::WindowId id) { focusRequests.append(id); };
        return result;
    }
};

Config::Config zoomConfig()
{
    Config::Config config = instantConfig();
    config.overview.enabled = true;
    return config;
}

const QList<Layout::OverviewRequest> EveryRequest {
    Layout::OverviewRequest::Toggle, Layout::OverviewRequest::Open, Layout::OverviewRequest::Close};

void performEveryRequest(Fixture &fixture)
{
    QVERIFY(fixture.perform(QStringLiteral("toggle-overview")).ok);
    QVERIFY(fixture.perform(QStringLiteral("open-overview")).ok);
    QVERIFY(fixture.perform(QStringLiteral("close-overview")).ok);
}

}

class TestLayoutOverviewRouting : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void withTheOverviewOnEveryRequestGoesToTheHook()
    {
        Calls calls;
        Fixture fixture(zoomConfig(), QRectF(0, 0, 1920, 1080), calls.hooks());
        performEveryRequest(fixture);
        QCOMPARE(calls.requests, EveryRequest);
    }

    void withTheOverviewOffEveryRequestStillGoesToTheHook()
    {
        Calls calls;
        Fixture fixture(instantConfig(), QRectF(0, 0, 1920, 1080), calls.hooks());
        performEveryRequest(fixture);
        QCOMPARE(calls.requests, EveryRequest);
    }

    void aRepeatedRequestReachesTheHookEveryTime()
    {
        Calls calls;
        Fixture fixture(zoomConfig(), QRectF(0, 0, 1920, 1080), calls.hooks());
        QVERIFY(fixture.perform(QStringLiteral("open-overview")).ok);
        QVERIFY(fixture.perform(QStringLiteral("open-overview")).ok);
        QCOMPARE(calls.requests, (QList<Layout::OverviewRequest> {Layout::OverviewRequest::Open, Layout::OverviewRequest::Open}));
    }

    void withoutAHookTheRequestIsDroppedLoudly()
    {
        Fixture fixture(zoomConfig());
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("no overview hook is installed")));
        QVERIFY(fixture.perform(QStringLiteral("open-overview")).ok);
    }

    void focusingAWindowAsksForItWhereFollowingKWinDoesNot()
    {
        Calls calls;
        Fixture fixture(zoomConfig(), QRectF(0, 0, 1920, 1080), calls.hooks());
        const Layout::WindowId first = fixture.add(QStringLiteral("first"));
        const Layout::WindowId second = fixture.add(QStringLiteral("second"));
        fixture.settle();
        calls.focusRequests.clear();
        fixture.engine().activateWindow(first);
        fixture.settle();
        QVERIFY(calls.focusRequests.isEmpty());
        fixture.engine().focusWindow(second);
        fixture.settle();
        QCOMPARE(fixture.focused(), std::optional(second));
        QCOMPARE(calls.focusRequests, QList<Layout::WindowId> {second});
    }

    void movingAWorkspaceChangesOnlyTheOrder()
    {
        Fixture fixture(zoomConfig());
        const Layout::WindowId first = fixture.add(QStringLiteral("first"));
        QVERIFY(fixture.perform(QStringLiteral("focus-workspace"), {QStringLiteral("2")}).ok);
        const Layout::WindowId second = fixture.add(QStringLiteral("second"));
        QVERIFY(fixture.perform(QStringLiteral("focus-workspace"), {QStringLiteral("1")}).ok);
        fixture.settle();
        const Layout::WorkspaceId one = fixture.state(first).workspace;
        const Layout::WorkspaceId two = fixture.state(second).workspace;
        fixture.engine().moveWorkspace(QStringLiteral("DP-1"), 2, 1);
        fixture.settle();
        QList<Layout::WorkspaceId> order;
        for (const Layout::WorkspaceState &workspace : fixture.engine().workspaceStates()) {
            order.append(workspace.id);
        }
        QCOMPARE(order.mid(0, 2), (QList<Layout::WorkspaceId> {two, one}));
        QCOMPARE(fixture.focused(), std::optional(first));
        QCOMPARE(fixture.state(first).workspace, one);
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("there is no workspace 9")));
        fixture.engine().moveWorkspace(QStringLiteral("DP-1"), 9, 1);
    }
};

QTEST_MAIN(TestLayoutOverviewRouting)
#include "test_layout_overviewrouting.moc"
