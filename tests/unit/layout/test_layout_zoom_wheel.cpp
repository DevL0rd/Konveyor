#include "zoomrig.h"

#include <QTest>

#include <stdexcept>

class TestLayoutZoomWheel : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void aKdeStateWithoutAStepIsRejected()
    {
        Rig rig;
        QVERIFY_THROWS_EXCEPTION(
            std::invalid_argument, rig.model.wheel(120, rig.focus, KdeState {1.0, false, 1.0, 180ms}, rig.at(0ms), rig.at(0ms)));
        QVERIFY_THROWS_EXCEPTION(
            std::invalid_argument, rig.model.wheel(120, rig.focus, KdeState {1.0, false, 1.2, 0ms}, rig.at(0ms), rig.at(0ms)));
    }

    void wheelNotchesAccumulateAndOpposingNotchesResetTheRemainder()
    {
        Rig rig;
        rig.model.wheel(60, rig.focus, kdeState(), rig.at(0ms), rig.at(0ms));
        QVERIFY(rig.model.takeMagnifierTargets().empty());
        rig.model.wheel(60, rig.focus, kdeState(), rig.at(1ms), rig.at(1ms));
        const std::vector<double> targets = rig.model.takeMagnifierTargets();
        QCOMPARE(targets.size(), std::size_t(1));
        QVERIFY(near(targets.front(), 1.2));
        QVERIFY(rig.model.takeMagnifierTargets().empty());
        rig.model.wheel(60, rig.focus, kdeState(1.2, true), rig.at(2ms), rig.at(2ms));
        rig.model.wheel(-60, rig.focus, kdeState(1.2, true), rig.at(3ms), rig.at(3ms));
        QVERIFY(rig.model.takeMagnifierTargets().empty());
    }

    void aDownwardNotchWithoutMagnificationOpensTheOverviewAndAnUpwardOneClosesIt()
    {
        Rig rig;
        rig.model.wheel(-120, rig.focus, kdeState(), rig.at(0ms), rig.at(0ms));
        QVERIFY(near(rig.model.state().u, rig.overviewLog()));
        rig.model.wheel(120, rig.focus, kdeState(), rig.at(1ms), rig.at(1ms));
        QCOMPARE(rig.model.state().u, 0.0);
    }

    void notchesInsideTheOverviewZoomByOneKdeStepDownToTheFloor()
    {
        Rig rig(instant(), {makeWide()});
        rig.model.wheel(-120, rig.focus, kdeState(), rig.at(0ms), rig.at(0ms));
        const double overview = rig.overviewLog();
        QVERIFY(near(rig.model.state().u, overview));
        rig.model.wheel(-120, rig.focus, kdeState(), rig.at(1ms), rig.at(1ms));
        QVERIFY(near(rig.model.state().u, overview - std::log(1.2)));
        rig.model.wheel(-120, rig.focus, kdeState(), rig.at(2ms), rig.at(2ms));
        QVERIFY(near(rig.model.state().u, overview - 2 * std::log(1.2)));
        rig.model.wheel(120, rig.focus, kdeState(), rig.at(3ms), rig.at(3ms));
        QVERIFY(near(rig.model.state().u, overview - std::log(1.2)));
        for (int notch = 0; notch < 30; ++notch) {
            rig.model.wheel(
                -120, rig.focus, kdeState(), rig.at(std::chrono::milliseconds(10 + notch)), rig.at(std::chrono::milliseconds(10 + notch)));
        }
        QVERIFY(near(rig.model.state().u, rig.floorLog()));
    }

    void anUpwardNotchFromBelowTheOverviewStopsAtItBeforeLanding()
    {
        Rig rig(instant(), {makeWide()});
        rig.model.wheel(-120, rig.focus, kdeState(), rig.at(0ms), rig.at(0ms));
        rig.model.wheel(-120, rig.focus, kdeState(), rig.at(1ms), rig.at(1ms));
        rig.model.wheel(120, rig.focus, kdeState(), rig.at(2ms), rig.at(2ms));
        QVERIFY(near(rig.model.state().u, rig.overviewLog()));
        rig.model.wheel(120, rig.focus, kdeState(), rig.at(3ms), rig.at(3ms));
        QCOMPARE(rig.model.state().u, 0.0);
    }

    void zoomingInOverAnotherRowLandsThere()
    {
        Rig rig;
        rig.model.zoomTo(ZoomTarget::Overview, rig.at(0ms));
        rig.evaluate(16ms);
        rig.focus.point = QPointF(960, 870);
        rig.model.wheel(120, rig.focus, kdeState(), rig.at(32ms), rig.at(32ms));
        rig.evaluate(48ms);
        QCOMPARE(rig.model.state().u, 0.0);
        const std::optional<ReturnWorkspace> landing = rig.model.takeLanding();
        QVERIFY(landing.has_value());
        QCOMPARE(landing->row, 2);
    }

    void aDownwardNotchFirstUndoesTheMagnification()
    {
        Rig rig;
        rig.model.wheel(-120, rig.focus, kdeState(1.2, true), rig.at(0ms), rig.at(0ms));
        const std::vector<double> targets = rig.model.takeMagnifierTargets();
        QCOMPARE(targets.size(), std::size_t(1));
        QVERIFY(near(targets.front(), 1.0));
        QCOMPARE(rig.model.state().u, 0.0);
    }

    void aDownwardNotchWhileTheMagnifierIsStillSettlingWaitsForItToRest()
    {
        Rig rig;
        rig.model.wheel(-120, rig.focus, kdeState(1.0, true), rig.at(0ms), rig.at(0ms));
        QVERIFY(rig.model.awaitingKdeRest());
        QCOMPARE(rig.model.state().u, 0.0);
        rig.model.kdeActivityChanged(false, rig.at(10ms));
        QVERIFY(!rig.model.awaitingKdeRest());
        QVERIFY(near(rig.model.state().u, rig.overviewLog()));
    }

    void aContinuousWheelInFromTheOverviewStopsAtOneUntilTheWheelRests()
    {
        Rig rig;
        rig.model.wheel(-120, rig.focus, kdeState(), rig.at(0ms), rig.at(0ms));
        QVERIFY(near(rig.model.state().u, rig.overviewLog()));
        for (int notch = 1; notch <= 10; ++notch) {
            const Duration time = rig.at(std::chrono::milliseconds(notch * 20));
            rig.model.wheel(120, rig.focus, kdeState(), time, time);
        }
        QCOMPARE(rig.model.state().u, 0.0);
        QVERIFY(rig.model.takeMagnifierTargets().empty());
        rig.model.wheel(120, rig.focus, kdeState(), rig.at(379ms), rig.at(379ms));
        QVERIFY(rig.model.takeMagnifierTargets().empty());
        rig.model.wheel(120, rig.focus, kdeState(), rig.at(559ms), rig.at(559ms));
        const std::vector<double> targets = rig.model.takeMagnifierTargets();
        QCOMPARE(targets.size(), std::size_t(1));
        QVERIFY(near(targets.front(), 1.2));
    }

    void aContinuousWheelOutOfTheMagnifierStopsAtOneUntilTheWheelRests()
    {
        Rig rig;
        rig.model.wheel(240, rig.focus, kdeState(), rig.at(0ms), rig.at(0ms));
        rig.model.takeMagnifierTargets();
        rig.model.wheel(-120, rig.focus, kdeState(1.44), rig.at(20ms), rig.at(20ms));
        rig.model.wheel(-120, rig.focus, kdeState(1.2), rig.at(40ms), rig.at(40ms));
        const std::vector<double> down = rig.model.takeMagnifierTargets();
        QVERIFY(!down.empty() && down.back() == 1.0);
        for (int notch = 3; notch <= 10; ++notch) {
            const Duration time = rig.at(std::chrono::milliseconds(notch * 20));
            rig.model.wheel(-120, rig.focus, kdeState(), time, time);
        }
        QCOMPARE(rig.model.state().u, 0.0);
        QCOMPARE(rig.model.state().target, ZoomTarget::Workspace);
        rig.model.wheel(-120, rig.focus, kdeState(), rig.at(380ms), rig.at(380ms));
        QVERIFY(near(rig.model.state().u, rig.overviewLog()));
    }

    void disablingTheMagnifierSkipsItsSteps()
    {
        ZoomSettings settings = instant();
        settings.magnifier = false;
        Rig rig(settings);
        rig.model.wheel(120, rig.focus, kdeState(), rig.at(0ms), rig.at(0ms));
        QVERIFY(rig.model.takeMagnifierTargets().empty());
    }
};

QTEST_APPLESS_MAIN(TestLayoutZoomWheel)
#include "test_layout_zoom_wheel.moc"
