#include "anim/animation.h"
#include "manualclock.h"

#include <QTest>

using namespace std::chrono_literals;
using Konveyor::Anim::Animation;
using Konveyor::Anim::Curve;
using Konveyor::Anim::Duration;
using Konveyor::Anim::ManualClock;
using Konveyor::Config::AnimationParams;
using Konveyor::Config::EasingCurve;

namespace
{

AnimationParams springConfig(double dampingRatio, double stiffness)
{
    Konveyor::Config::SpringParams params;
    params.dampingRatio = dampingRatio;
    params.stiffness = stiffness;
    params.epsilon = 0.0001;
    return AnimationParams {true, params};
}

}

class TestAnimationVelocity : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void aLinearEaseHasAConstantVelocity()
    {
        ManualClock clock(Duration::zero());
        const Animation animation = Animation::ease(clock, 0.0, 2.0, 0.0, 1000ms, Curve(EasingCurve::Linear));
        clock.setRawNow(Duration(250ms));
        QVERIFY(qAbs(animation.velocity() - 2.0) < 1e-6);
        clock.setRawNow(Duration(750ms));
        QVERIFY(qAbs(animation.velocity() - 2.0) < 1e-6);
    }

    void aClockThatSkipsAnimationsGivesNoVelocity()
    {
        ManualClock clock(Duration::zero());
        const Animation animation = Animation::ease(clock, 0.0, 2.0, 0.0, 1000ms, Curve(EasingCurve::Linear));
        clock.setRawNow(Duration(250ms));
        QVERIFY(animation.velocity() > 0.0);
        clock.setSkipAnimations(true);
        QCOMPARE(animation.velocity(), 0.0);
        clock.setSkipAnimations(false);
        QVERIFY(animation.velocity() > 0.0);
    }

    void aFinishedAnimationHasNoVelocity()
    {
        ManualClock clock(Duration::zero());
        const Animation animation = Animation::ease(clock, 0.0, 2.0, 0.0, 1000ms, Curve(EasingCurve::Linear));
        clock.setRawNow(Duration(1500ms));
        QCOMPARE(animation.velocity(), 0.0);
    }

    void aSpringStartsWithItsInitialVelocity()
    {
        ManualClock clock(Duration::zero());
        const Animation animation(clock, 0.0, 1.0, 3.0, springConfig(1.0, 800));
        QVERIFY2(
            qAbs(animation.velocityAt(Duration::zero()) - 3.0) < 0.3, qPrintable(QString::number(animation.velocityAt(Duration::zero()))));
    }

    void aSpringSlowsDownAndSettles()
    {
        ManualClock clock(Duration::zero());
        const Animation animation(clock, 0.0, 1.0, 0.0, springConfig(1.0, 800));
        clock.setRawNow(Duration(40ms));
        const double early = animation.velocity();
        clock.setRawNow(Duration(300ms));
        const double late = animation.velocity();
        QVERIFY(early > 0.0);
        QVERIFY(late >= 0.0);
        QVERIFY(late < early);
        clock.setRawNow(Duration(5s));
        QCOMPARE(animation.velocity(), 0.0);
    }

    void aDecreasingAnimationHasANegativeVelocity()
    {
        ManualClock clock(Duration::zero());
        const Animation animation = Animation::ease(clock, 1.0, 0.0, 0.0, 1000ms, Curve(EasingCurve::Linear));
        clock.setRawNow(Duration(500ms));
        QVERIFY(animation.velocity() < 0.0);
    }

    void beforeItStartsAnAnimationHasNoVelocity()
    {
        ManualClock clock(Duration(1s));
        const Animation animation = Animation::ease(clock, 0.0, 1.0, 0.0, 1000ms, Curve(EasingCurve::Linear));
        QCOMPARE(animation.velocityAt(Duration(500ms)), 0.0);
    }

    void aDisabledAnimationHasNoVelocity()
    {
        ManualClock clock(Duration::zero());
        AnimationParams params = springConfig(1.0, 800);
        params.enabled = false;
        const Animation animation(clock, 0.0, 1.0, 2.0, params);
        QCOMPARE(animation.velocity(), 0.0);
    }

    void aFastClockScalesTheVelocityToRealTime()
    {
        ManualClock clock(Duration::zero());
        clock.setRate(2.0);
        const Animation animation = Animation::ease(clock, 0.0, 2.0, 0.0, 1000ms, Curve(EasingCurve::Linear));
        clock.setRawNow(Duration(100ms));
        QVERIFY(qAbs(animation.velocity() - 4.0) < 1e-6);
    }
};

QTEST_APPLESS_MAIN(TestAnimationVelocity)
#include "test_animation_velocity.moc"
