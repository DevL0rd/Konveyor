#include "zoomrig.h"

#include <QTest>

#include <cmath>

class TestLayoutZoomMagnifier : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void aPinchOutOfTheMagnifierStopsAtOne()
    {
        Rig rig;
        rig.model.beginDirect(ZoomDevice::TouchpadPinch, rig.focus, kdeState(1.44, false), rig.at(0ms));
        rig.model.pinchTo(0.3, rig.focus, rig.at(10ms));
        const std::vector<double> targets = rig.model.takeMagnifierTargets();
        QVERIFY(!targets.empty() && targets.back() == 1.0);
        QVERIFY(!rig.model.awaitingKdeRest());
        QCOMPARE(rig.model.state().u, 0.0);
        rig.model.pinchTo(0.1, rig.focus, rig.at(20ms));
        QCOMPARE(rig.model.state().u, 0.0);
        rig.model.endDirect(rig.at(30ms));
        QCOMPARE(rig.model.state().target, ZoomTarget::Workspace);
        QCOMPARE(rig.model.state().u, 0.0);
    }

    void aNewPinchAfterStoppingAtOneEntersTheOverview()
    {
        Rig rig;
        rig.model.beginDirect(ZoomDevice::TouchpadPinch, rig.focus, kdeState(1.44, false), rig.at(0ms));
        rig.model.pinchTo(0.3, rig.focus, rig.at(10ms));
        rig.model.endDirect(rig.at(20ms));
        rig.model.beginDirect(ZoomDevice::TouchpadPinch, rig.focus, kdeState(1.0, false), rig.at(30ms));
        rig.model.pinchTo(0.3, rig.focus, rig.at(40ms));
        QVERIFY(rig.model.state().u < -0.5);
    }

    void aPinchOutWhileTheMagnifierStillSettlesToOneWaitsForItToRest()
    {
        Rig rig;
        rig.model.beginDirect(ZoomDevice::TouchpadPinch, rig.focus, kdeState(1.0, true), rig.at(0ms));
        rig.model.pinchTo(0.8, rig.focus, rig.at(10ms));
        QVERIFY(rig.model.awaitingKdeRest());
        QCOMPARE(rig.model.state().u, 0.0);
        rig.model.kdeActivityChanged(false, rig.at(200ms));
        QVERIFY(!rig.model.awaitingKdeRest());
        rig.model.pinchTo(0.4, rig.focus, rig.at(210ms));
        QVERIFY(near(rig.model.state().u, std::log(0.5)));
    }

    void aPinchInFromTheOverviewStopsAtOneAndLands()
    {
        Rig rig;
        rig.model.zoomTo(ZoomTarget::Overview, rig.at(0ms));
        rig.evaluate(16ms);
        rig.model.beginDirect(ZoomDevice::TouchpadPinch, rig.focus, kdeState(), rig.at(20ms));
        rig.model.pinchTo(50.0, rig.focus, rig.at(30ms));
        QCOMPARE(rig.model.state().u, 0.0);
        QCOMPARE(rig.model.state().target, ZoomTarget::Workspace);
        QVERIFY(rig.model.takeMagnifierTargets().empty());
        rig.model.pinchTo(80.0, rig.focus, rig.at(40ms));
        rig.model.endDirect(rig.at(50ms));
        QVERIFY(rig.model.takeMagnifierTargets().empty());
        QCOMPARE(rig.model.state().u, 0.0);
        rig.model.beginDirect(ZoomDevice::TouchpadPinch, rig.focus, kdeState(), rig.at(60ms));
        rig.model.pinchTo(2.0, rig.focus, rig.at(70ms));
        QVERIFY(!rig.model.takeMagnifierTargets().empty());
    }

    void stepsBackDownToOneAskForExactlyOne()
    {
        Rig rig;
        rig.model.wheel(360, rig.focus, kdeState(), rig.at(0ms), rig.at(0ms));
        rig.model.wheel(-360, rig.focus, kdeState(1.728, true), rig.at(1ms), rig.at(1ms));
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
