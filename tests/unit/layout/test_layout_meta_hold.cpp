#include "layout/common/metahold.h"

#include <QTest>

using namespace std::chrono_literals;
using Konveyor::Anim::Duration;
using Konveyor::Layout::MetaHold;
using Konveyor::Layout::MetaHoldStep;

namespace
{

MetaHold hold(std::optional<Duration> minimap, std::optional<Duration> peek)
{
    MetaHold result;
    result.setOptions({minimap, peek});
    return result;
}

}

class TestLayoutMetaHold : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void aLoneMetaPressArmsWhenAnyStageIsConfigured()
    {
        MetaHold both = hold(200ms, 400ms);
        QVERIFY(both.metaPressed(true).arm);
        MetaHold none = hold(std::nullopt, std::nullopt);
        QCOMPARE(none.metaPressed(true), MetaHoldStep {});
        MetaHold chord = hold(200ms, 400ms);
        QVERIFY(chord.metaPressed(false).arm);
        QVERIFY(chord.delayPassed(true).showMinimap);
        QCOMPARE(chord.nextDelay(), std::nullopt);
        MetaHold peekOnly = hold(std::nullopt, 400ms);
        QCOMPARE(peekOnly.metaPressed(false), MetaHoldStep {});
    }

    void theFirstDelayIsTheMinimapDelayThenTheRemainderOfThePeekDelay()
    {
        MetaHold machine = hold(200ms, 500ms);
        machine.metaPressed(true);
        QCOMPARE(machine.nextDelay(), std::optional<Duration>(200ms));
        QVERIFY(machine.delayPassed(true).showMinimap);
        QCOMPARE(machine.nextDelay(), std::optional<Duration>(300ms));
        QVERIFY(machine.isMinimapShown());
        QVERIFY(!machine.isPeeking());
        QVERIFY(machine.delayPassed(true).beginPeek);
        QVERIFY(machine.isPeeking());
        QVERIFY(machine.isMinimapShown());
        QCOMPARE(machine.nextDelay(), std::nullopt);
    }

    void withoutAMinimapThePeekDelayIsTheFirstDelay()
    {
        MetaHold machine = hold(std::nullopt, 400ms);
        machine.metaPressed(true);
        QCOMPARE(machine.nextDelay(), std::optional<Duration>(400ms));
        QVERIFY(machine.delayPassed(true).beginPeek);
        QVERIFY(!machine.isMinimapShown());
    }

    void withoutPeekTheMinimapStaysUntilMetaIsReleased()
    {
        MetaHold machine = hold(200ms, std::nullopt);
        machine.metaPressed(true);
        QVERIFY(machine.delayPassed(true).showMinimap);
        QCOMPARE(machine.nextDelay(), std::nullopt);
        const MetaHoldStep release = machine.metaReleased(false);
        QVERIFY(release.hideMinimap);
        QVERIFY(release.swallowRelease);
        QVERIFY(!machine.isMinimapShown());
    }

    void anotherKeyBeforeTheMinimapDelayStillShowsTheMinimapButNoPeek()
    {
        MetaHold machine = hold(200ms, 400ms);
        machine.metaPressed(true);
        QCOMPARE(machine.otherKeyPressed(), MetaHoldStep {});
        QCOMPARE(machine.otherKeyPressed(), MetaHoldStep {});
        QCOMPARE(machine.nextDelay(), std::optional<Duration>(200ms));
        QVERIFY(machine.delayPassed(true).showMinimap);
        QVERIFY(machine.isMinimapShown());
        QCOMPARE(machine.nextDelay(), std::nullopt);
        QVERIFY(machine.metaReleased(false).hideMinimap);
    }

    void anotherKeyWithoutAMinimapDisarmsThePeekAndLetsTheReleasePass()
    {
        MetaHold machine = hold(std::nullopt, 400ms);
        machine.metaPressed(true);
        QVERIFY(machine.otherKeyPressed().disarm);
        QCOMPARE(machine.metaReleased(false), MetaHoldStep {});
    }

    void aPointerActionBeforeTheMinimapDelayCancelsOnlyThePeek()
    {
        MetaHold machine = hold(200ms, 400ms);
        machine.metaPressed(true);
        QCOMPARE(machine.pointerUsed(), MetaHoldStep {});
        QVERIFY(machine.delayPassed(true).showMinimap);
        QCOMPARE(machine.nextDelay(), std::nullopt);
        MetaHold peekOnly = hold(std::nullopt, 400ms);
        peekOnly.metaPressed(true);
        QVERIFY(peekOnly.pointerUsed().disarm);
        QCOMPARE(peekOnly.pointerUsed(), MetaHoldStep {});
    }

    void aNewHoldAfterACancelledPeekPeeksAgain()
    {
        MetaHold machine = hold(200ms, 400ms);
        machine.metaPressed(true);
        machine.otherKeyPressed();
        machine.delayPassed(true);
        machine.metaReleased(false);
        machine.metaPressed(true);
        machine.delayPassed(true);
        QCOMPARE(machine.nextDelay(), std::optional<Duration>(200ms));
    }

    void aTapReleaseDisarmsWithoutSwallowingTheRelease()
    {
        MetaHold machine = hold(200ms, 400ms);
        machine.metaPressed(true);
        const MetaHoldStep release = machine.metaReleased(false);
        QVERIFY(release.disarm);
        QVERIFY(!release.swallowRelease);
    }

    void aDisallowedDelayDropsBackToIdle()
    {
        MetaHold machine = hold(200ms, 400ms);
        machine.metaPressed(true);
        QCOMPARE(machine.delayPassed(false), MetaHoldStep {});
        QCOMPARE(machine.nextDelay(), std::nullopt);
        QVERIFY(!machine.isMinimapShown());
    }

    void aKeyWhileShownKeepsTheMinimapUntilRelease()
    {
        MetaHold machine = hold(200ms, 400ms);
        machine.metaPressed(true);
        machine.delayPassed(true);
        QCOMPARE(machine.otherKeyPressed(), MetaHoldStep {});
        QVERIFY(machine.isMinimapShown());
        QVERIFY(machine.metaReleased(false).swallowRelease);
    }

    void aKeyWhilePeekingEndsThePeekAndKeepsTheMinimap()
    {
        MetaHold machine = hold(200ms, 400ms);
        machine.metaPressed(true);
        machine.delayPassed(true);
        machine.delayPassed(true);
        const MetaHoldStep step = machine.otherKeyPressed();
        QVERIFY(step.endPeek);
        QVERIFY(!machine.isPeeking());
        QVERIFY(machine.isMinimapShown());
    }

    void releasingWhilePeekingEndsThePeekAndHidesTheMinimap()
    {
        MetaHold machine = hold(200ms, 400ms);
        machine.metaPressed(true);
        machine.delayPassed(true);
        machine.delayPassed(true);
        const MetaHoldStep release = machine.metaReleased(false);
        QVERIFY(release.endPeek);
        QVERIFY(release.hideMinimap);
        QVERIFY(release.swallowRelease);
    }

    void releasingWhilePeekingAndDraggingWaitsForTheDrop()
    {
        MetaHold machine = hold(200ms, 400ms);
        machine.metaPressed(true);
        machine.delayPassed(true);
        machine.delayPassed(true);
        const MetaHoldStep release = machine.metaReleased(true);
        QVERIFY(!release.endPeek);
        QVERIFY(machine.isPeeking());
        QVERIFY(machine.dragEnded().endPeek);
        QVERIFY(!machine.isPeeking());
        QCOMPARE(machine.dragEnded(), MetaHoldStep {});
    }

    void pressingMetaAgainWhileAwaitingTheDropResumesThePeek()
    {
        MetaHold machine = hold(200ms, 400ms);
        machine.metaPressed(true);
        machine.delayPassed(true);
        machine.delayPassed(true);
        machine.metaReleased(true);
        const MetaHoldStep again = machine.metaPressed(true);
        QVERIFY(again.showMinimap);
        QVERIFY(machine.isPeeking());
    }

    void resetReportsWhatEveryPhaseHadOpen()
    {
        MetaHold armed = hold(200ms, 400ms);
        armed.metaPressed(true);
        QVERIFY(armed.reset().disarm);

        MetaHold shown = hold(200ms, 400ms);
        shown.metaPressed(true);
        shown.delayPassed(true);
        QVERIFY(shown.reset().hideMinimap);

        MetaHold peeking = hold(200ms, 400ms);
        peeking.metaPressed(true);
        peeking.delayPassed(true);
        peeking.delayPassed(true);
        const MetaHoldStep step = peeking.reset();
        QVERIFY(step.hideMinimap);
        QVERIFY(step.endPeek);

        MetaHold idle = hold(200ms, 400ms);
        QCOMPARE(idle.reset(), MetaHoldStep {});
    }
};

QTEST_APPLESS_MAIN(TestLayoutMetaHold)
#include "test_layout_meta_hold.moc"
