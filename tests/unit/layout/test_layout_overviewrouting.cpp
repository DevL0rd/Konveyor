#include "helpers.h"

using namespace LayoutTest;

namespace
{

struct Calls
{
    QList<Layout::OverviewRequest> requests;
    int toggles = 0;
    QList<bool> opened;

    Layout::Hooks hooks()
    {
        Layout::Hooks result;
        result.requestOverview = [this](Layout::OverviewRequest request) { requests.append(request); };
        result.toggleOverview = [this] { toggles += 1; };
        result.setOverviewOpen = [this](bool open) { opened.append(open); };
        return result;
    }
};

Config::Config zoomConfig()
{
    Config::Config config = instantConfig();
    config.overview.enabled = true;
    return config;
}

}

class TestLayoutOverviewRouting : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void withTheOverviewOnEveryRequestGoesToTheZoomHook()
    {
        Calls calls;
        Fixture fixture(zoomConfig(), QRectF(0, 0, 1920, 1080), calls.hooks());
        QVERIFY(fixture.perform(QStringLiteral("toggle-overview")).ok);
        QVERIFY(fixture.perform(QStringLiteral("open-overview")).ok);
        QVERIFY(fixture.perform(QStringLiteral("close-overview")).ok);
        fixture.engine().setOverviewOpen(true);
        fixture.engine().setOverviewOpen(false);
        QCOMPARE(calls.requests,
            (QList<Layout::OverviewRequest> {Layout::OverviewRequest::Toggle, Layout::OverviewRequest::Open, Layout::OverviewRequest::Close,
                Layout::OverviewRequest::Open, Layout::OverviewRequest::Close}));
        QCOMPARE(calls.toggles, 0);
        QVERIFY(calls.opened.isEmpty());
    }

    void withTheOverviewOnTheZoomOwnsTheEngineState()
    {
        Calls calls;
        Fixture fixture(zoomConfig(), QRectF(0, 0, 1920, 1080), calls.hooks());
        QVERIFY(fixture.perform(QStringLiteral("open-overview")).ok);
        QVERIFY(!fixture.engine().isOverviewOpen());
        fixture.engine().setOverviewShown(true);
        QVERIFY(fixture.engine().isOverviewOpen());
        fixture.engine().setOverviewShown(false);
        QVERIFY(!fixture.engine().isOverviewOpen());
    }

    void withTheOverviewOnARepeatedRequestStillReachesTheZoomHook()
    {
        Calls calls;
        Fixture fixture(zoomConfig(), QRectF(0, 0, 1920, 1080), calls.hooks());
        fixture.engine().setOverviewShown(true);
        fixture.engine().setOverviewOpen(true);
        fixture.engine().setOverviewOpen(false);
        QCOMPARE(calls.requests, (QList<Layout::OverviewRequest> {Layout::OverviewRequest::Open, Layout::OverviewRequest::Close}));
        QVERIFY(fixture.engine().isOverviewOpen());
    }

    void settingTheShownStateCallsNoHook()
    {
        Calls calls;
        Fixture fixture(zoomConfig(), QRectF(0, 0, 1920, 1080), calls.hooks());
        fixture.engine().setOverviewShown(true);
        fixture.engine().setOverviewShown(false);
        QVERIFY(calls.requests.isEmpty());
        QCOMPARE(calls.toggles, 0);
        QVERIFY(calls.opened.isEmpty());
    }

    void withTheOverviewOnAndNoZoomHookTheRequestIsDroppedLoudly()
    {
        Fixture fixture(zoomConfig());
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("no zoom hook is installed")));
        QVERIFY(fixture.perform(QStringLiteral("open-overview")).ok);
        QVERIFY(!fixture.engine().isOverviewOpen());
    }

    void withTheOverviewOffEveryRequestGoesToKde()
    {
        Calls calls;
        Fixture fixture(instantConfig(), QRectF(0, 0, 1920, 1080), calls.hooks());
        QVERIFY(fixture.perform(QStringLiteral("toggle-overview")).ok);
        QVERIFY(fixture.engine().isOverviewOpen());
        QCOMPARE(calls.toggles, 1);
        QVERIFY(fixture.perform(QStringLiteral("close-overview")).ok);
        QVERIFY(fixture.perform(QStringLiteral("open-overview")).ok);
        QCOMPARE(calls.opened, (QList<bool> {false, true}));
        QVERIFY(calls.requests.isEmpty());
        QVERIFY(fixture.engine().isOverviewOpen());
    }

    void withTheOverviewOffASetToTheCurrentStateCallsNothing()
    {
        Calls calls;
        Fixture fixture(instantConfig(), QRectF(0, 0, 1920, 1080), calls.hooks());
        fixture.engine().setOverviewOpen(false);
        QVERIFY(calls.opened.isEmpty());
        fixture.engine().setOverviewOpen(true);
        fixture.engine().setOverviewOpen(true);
        QCOMPARE(calls.opened, (QList<bool> {true}));
    }

    void switchingTheOverviewOffAtRuntimeSwitchesTheRoute()
    {
        Calls calls;
        Fixture fixture(zoomConfig(), QRectF(0, 0, 1920, 1080), calls.hooks());
        QVERIFY(fixture.perform(QStringLiteral("open-overview")).ok);
        fixture.setConfig(instantConfig());
        QVERIFY(fixture.perform(QStringLiteral("open-overview")).ok);
        QCOMPARE(calls.requests, (QList<Layout::OverviewRequest> {Layout::OverviewRequest::Open}));
        QCOMPARE(calls.opened, (QList<bool> {true}));
    }
};

QTEST_MAIN(TestLayoutOverviewRouting)
#include "test_layout_overviewrouting.moc"
