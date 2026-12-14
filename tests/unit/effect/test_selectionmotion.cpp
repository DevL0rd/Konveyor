#include "config/sections.h"
#include "overview/selectionmotion.h"

#include <QTest>

using namespace std::chrono_literals;
using Konveyor::SelectionMotion;
using Konveyor::ShownRing;
using Konveyor::Anim::Duration;

namespace
{

constexpr Konveyor::Layout::WindowId First = 1;
constexpr Konveyor::Layout::WindowId Second = 2;

ShownRing ring(double lift)
{
    return ShownRing {QStringLiteral("DP-1"), QRectF(10, 20, 300, 200), {}, lift};
}

void configureDefault(SelectionMotion &motion, bool lifts = true, bool glide = true)
{
    motion.configure(Konveyor::Config::defaultAnimations(), lifts, glide);
    motion.setTime(Duration::zero());
}

}

class TestSelectionMotion : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void selectingLiftsTheWindowAndSettlingKeepsIt()
    {
        SelectionMotion motion;
        configureDefault(motion);
        motion.select(First);
        QVERIFY(motion.lifting(First));
        QVERIFY(motion.lift(First) < 0.1);
        motion.setTime(5s);
        QVERIFY(!motion.lifting(First));
        QVERIFY(motion.lift(First) > 0.99);
        motion.settle();
        QCOMPARE(motion.lifted(), QList<Konveyor::Layout::WindowId> {First});
        QCOMPARE(motion.lift(Second), 0.0);
    }

    void deselectingLowersAndForgetsTheWindow()
    {
        SelectionMotion motion;
        configureDefault(motion);
        motion.select(First);
        motion.setTime(5s);
        motion.settle();
        motion.select(Second);
        QVERIFY(motion.lifting(First));
        QVERIFY(motion.lifting(Second));
        motion.setTime(10s);
        motion.settle();
        QCOMPARE(motion.lifted(), QList<Konveyor::Layout::WindowId> {Second});
        QCOMPARE(motion.lift(First), 0.0);
        motion.select(std::nullopt);
        motion.setTime(15s);
        motion.settle();
        QVERIFY(motion.lifted().isEmpty());
    }

    void settleKeepsLiftsThatStillRun()
    {
        SelectionMotion motion;
        configureDefault(motion);
        motion.select(First);
        motion.setTime(40ms);
        motion.settle();
        QVERIFY(motion.lifting(First));
        QCOMPARE(motion.lifted(), QList<Konveyor::Layout::WindowId> {First});
    }

    void selectingTheSameWindowChangesNothing()
    {
        SelectionMotion motion;
        configureDefault(motion);
        motion.select(First);
        motion.setTime(40ms);
        const double before = motion.lift(First);
        motion.select(First);
        QCOMPARE(motion.lift(First), before);
        QVERIFY(motion.lifting(First));
    }

    void reselectingARunningLiftContinuesFromItsValue()
    {
        SelectionMotion motion;
        configureDefault(motion);
        motion.select(First);
        motion.setTime(40ms);
        const double risen = motion.lift(First);
        QVERIFY(risen > 0.0 && risen < 1.0);
        motion.select(Second);
        motion.select(First);
        QVERIFY(qAbs(motion.lift(First) - risen) < 0.05);
        QVERIFY(motion.lifting(First));
        motion.setTime(5s);
        QVERIFY(motion.lift(First) > 0.99);
    }

    void liftsThatAreNotAnimatedJump()
    {
        SelectionMotion motion;
        configureDefault(motion, false);
        motion.select(First);
        QCOMPARE(motion.lift(First), 1.0);
        QVERIFY(!motion.lifting(First));
        motion.select(Second);
        QCOMPARE(motion.lift(First), 0.0);
        QCOMPARE(motion.lift(Second), 1.0);
    }

    void aStillOverviewJumpsAndDropsRunningMotion()
    {
        SelectionMotion motion;
        configureDefault(motion);
        motion.ringShown(ring(0));
        motion.select(First);
        motion.select(Second);
        QVERIFY(motion.glide().has_value());
        motion.setStill(true);
        QVERIFY(!motion.glide().has_value());
        QVERIFY(!motion.glideFrom().has_value());
        QVERIFY(!motion.lifting(Second));
        motion.select(First);
        QCOMPARE(motion.lift(First), 1.0);
        QVERIFY(!motion.glide().has_value());
        motion.setStill(false);
        motion.select(Second);
        QVERIFY(motion.lifting(Second));
    }

    void disabledHoverAnimationJumps()
    {
        Konveyor::Config::Animations animations = Konveyor::Config::defaultAnimations();
        animations.overviewHover.enabled = false;
        SelectionMotion motion;
        motion.configure(animations, true, true);
        motion.ringShown(ring(0));
        motion.select(First);
        motion.select(Second);
        QCOMPARE(motion.lift(Second), 1.0);
        QVERIFY(!motion.lifting(Second));
        QVERIFY(!motion.glide().has_value());
    }

    void switchedOffAnimationsJump()
    {
        Konveyor::Config::Animations animations = Konveyor::Config::defaultAnimations();
        animations.enabled = false;
        SelectionMotion motion;
        motion.configure(animations, true, true);
        motion.select(First);
        QCOMPARE(motion.lift(First), 1.0);
        QVERIFY(!motion.lifting(First));
    }

    void glideRunsBetweenSelectionsWhileARingIsShown()
    {
        SelectionMotion motion;
        configureDefault(motion);
        motion.select(First);
        motion.select(Second);
        QVERIFY(!motion.glide().has_value());
        motion.ringShown(ring(0.5));
        motion.select(First);
        QVERIFY(motion.glide().has_value());
        QVERIFY(*motion.glide() < 0.1);
        QVERIFY(motion.glideFrom().has_value());
        QCOMPARE(motion.glideFrom()->output, QStringLiteral("DP-1"));
        QCOMPARE(motion.glideFrom()->lift, 0.5);
        motion.setTime(5s);
        QVERIFY(*motion.glide() > 0.99);
        motion.settle();
        QVERIFY(!motion.glide().has_value());
        QVERIFY(!motion.glideFrom().has_value());
    }

    void glideNeedsBothAPreviousAndANewSelection()
    {
        SelectionMotion motion;
        configureDefault(motion);
        motion.ringShown(ring(0));
        motion.select(First);
        QVERIFY(!motion.glide().has_value());
        motion.select(std::nullopt);
        QVERIFY(!motion.glide().has_value());
        motion.select(Second);
        QVERIFY(!motion.glide().has_value());
    }

    void turningTheGlideOffDropsARunningGlide()
    {
        SelectionMotion motion;
        configureDefault(motion);
        motion.ringShown(ring(0));
        motion.select(First);
        motion.select(Second);
        QVERIFY(motion.glide().has_value());
        configureDefault(motion, true, false);
        QVERIFY(!motion.glide().has_value());
        QVERIFY(!motion.glideFrom().has_value());
        motion.select(First);
        QVERIFY(!motion.glide().has_value());
    }

    void resetForgetsEverything()
    {
        SelectionMotion motion;
        configureDefault(motion);
        motion.ringShown(ring(0));
        motion.select(First);
        motion.select(Second);
        motion.reset();
        QVERIFY(motion.lifted().isEmpty());
        QVERIFY(!motion.glide().has_value());
        QVERIFY(!motion.glideFrom().has_value());
        motion.select(Second);
        QVERIFY(motion.lifting(Second));
        QVERIFY(!motion.glide().has_value());
    }
};

QTEST_GUILESS_MAIN(TestSelectionMotion)
#include "test_selectionmotion.moc"
