#include "zoomrig.h"

#include <QTest>

class TestLayoutZoomMagnifier : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void releasingAPinchWhileTheMagnifierSettlesToOneOpensTheOverviewOnceItRests()
    {
        Rig rig;
        rig.model.beginDirect(ZoomDevice::TouchpadPinch, rig.focus, kdeState(1.44, false), rig.at(0ms));
        rig.model.pinchTo(0.3, rig.focus, rig.at(10ms));
        QVERIFY(rig.model.awaitingKdeRest());
        rig.model.endDirect(rig.at(20ms));
        QVERIFY(rig.model.awaitingKdeRest());
        QCOMPARE(rig.model.state().u, 0.0);
        rig.model.kdeActivityChanged(false, rig.at(200ms));
        QVERIFY(!rig.model.awaitingKdeRest());
        QCOMPARE(rig.model.state().target, ZoomTarget::Overview);
        QVERIFY(near(rig.model.state().u, rig.overviewLog()));
    }

    void releasingAPinchJustPastOneWhileTheMagnifierSettlesStaysAtTheWorkspace()
    {
        Rig rig;
        rig.model.beginDirect(ZoomDevice::TouchpadPinch, rig.focus, kdeState(1.2, false), rig.at(0ms));
        rig.model.pinchTo(0.8, rig.focus, rig.at(10ms));
        QVERIFY(rig.model.awaitingKdeRest());
        rig.model.endDirect(rig.at(20ms));
        QVERIFY(!rig.model.awaitingKdeRest());
        rig.model.kdeActivityChanged(false, rig.at(200ms));
        QCOMPARE(rig.model.state().target, ZoomTarget::Workspace);
        QCOMPARE(rig.model.state().u, 0.0);
    }

    void stepsBackDownToOneAskForExactlyOne()
    {
        Rig rig;
        rig.model.wheel(360, rig.focus, kdeState(), rig.at(0ms));
        rig.model.wheel(-360, rig.focus, kdeState(1.728, true), rig.at(1ms));
        const std::vector<double> outward = rig.model.takeMagnifierTargets();
        QVERIFY(!outward.empty());
        QVERIFY2(outward.back() == 1.0, qPrintable(QString::number(outward.back() - 1.0)));
        rig.model.beginDirect(ZoomDevice::TouchpadPinch, rig.focus, kdeState(), rig.at(2ms));
        rig.model.pinchTo(1.8, rig.focus, rig.at(3ms));
        rig.model.pinchTo(0.95, rig.focus, rig.at(4ms));
        const std::vector<double> pinched = rig.model.takeMagnifierTargets();
        QVERIFY(pinched.size() >= 2);
        QVERIFY2(pinched.back() == 1.0, qPrintable(QString::number(pinched.back() - 1.0)));
    }
};

QTEST_APPLESS_MAIN(TestLayoutZoomMagnifier)
#include "test_layout_zoom_magnifier.moc"
