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

class TestLayoutMetaHoldEdges : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void aChordPressWhileArmedWithoutAMinimapDisarms()
    {
        MetaHold machine = hold(std::nullopt, 400ms);
        QVERIFY(machine.metaPressed(true).arm);
        MetaHoldStep step = machine.metaPressed(false);
        QVERIFY(step.disarm);
        QCOMPARE(machine.nextDelay(), std::nullopt);
    }

    void aChordPressWhileArmedWithAMinimapOnlyCancelsThePeek()
    {
        MetaHold machine = hold(200ms, 400ms);
        QVERIFY(machine.metaPressed(true).arm);
        QCOMPARE(machine.metaPressed(false), MetaHoldStep {});
        QCOMPARE(machine.nextDelay(), std::optional<Duration>(200ms));
        QVERIFY(machine.delayPassed(true).showMinimap);
        QCOMPARE(machine.nextDelay(), std::nullopt);
    }

    void aLonePressWhileArmedChangesNothing()
    {
        MetaHold machine = hold(200ms, 400ms);
        machine.metaPressed(true);
        QCOMPARE(machine.metaPressed(true), MetaHoldStep {});
        QCOMPARE(machine.nextDelay(), std::optional<Duration>(200ms));
    }

    void aDisallowedPeekStageDropsAnArmedHoldButKeepsAShownMinimap()
    {
        MetaHold armed = hold(std::nullopt, 400ms);
        armed.metaPressed(true);
        QCOMPARE(armed.delayPassed(false), MetaHoldStep {});
        QCOMPARE(armed.nextDelay(), std::nullopt);
        QVERIFY(!armed.isPeeking());

        MetaHold shown = hold(200ms, 500ms);
        shown.metaPressed(true);
        QVERIFY(shown.delayPassed(true).showMinimap);
        QCOMPARE(shown.delayPassed(false), MetaHoldStep {});
        QVERIFY(shown.isMinimapShown());
        QVERIFY(!shown.isPeeking());
        QVERIFY(shown.delayPassed(true).beginPeek);
    }

    void aDisallowedMinimapStageDropsTheHold()
    {
        MetaHold machine = hold(200ms, 400ms);
        machine.metaPressed(true);
        QCOMPARE(machine.delayPassed(false), MetaHoldStep {});
        QVERIFY(!machine.isMinimapShown());
        QCOMPARE(machine.nextDelay(), std::nullopt);
    }

    void aDelayThatPassesWhileIdleOrPeekingDoesNothing()
    {
        MetaHold idle = hold(200ms, 400ms);
        QCOMPARE(idle.delayPassed(true), MetaHoldStep {});

        MetaHold peeking = hold(std::nullopt, 400ms);
        peeking.metaPressed(true);
        QVERIFY(peeking.delayPassed(true).beginPeek);
        QCOMPARE(peeking.delayPassed(true), MetaHoldStep {});
        QVERIFY(peeking.isPeeking());
    }

    void releasingWhileIdleOrAwaitingTheDropDoesNothing()
    {
        MetaHold idle = hold(200ms, 400ms);
        QCOMPARE(idle.metaReleased(false), MetaHoldStep {});
        QCOMPARE(idle.metaReleased(true), MetaHoldStep {});

        MetaHold awaiting = hold(std::nullopt, 400ms);
        awaiting.metaPressed(true);
        awaiting.delayPassed(true);
        QVERIFY(awaiting.metaReleased(true).swallowRelease);
        QVERIFY(awaiting.isPeeking());
        QCOMPARE(awaiting.metaReleased(false), MetaHoldStep {});
        QVERIFY(awaiting.isPeeking());
    }

    void aKeyWhileAwaitingTheDropAndWhileIdleDoesNothing()
    {
        MetaHold idle = hold(200ms, 400ms);
        QCOMPARE(idle.otherKeyPressed(), MetaHoldStep {});
        QCOMPARE(idle.pointerUsed(), MetaHoldStep {});
        QCOMPARE(idle.dragEnded(), MetaHoldStep {});
    }

    void aKeyWhilePeekingWithoutAMinimapGoesIdle()
    {
        MetaHold machine = hold(std::nullopt, 400ms);
        machine.metaPressed(true);
        machine.delayPassed(true);
        MetaHoldStep step = machine.otherKeyPressed();
        QVERIFY(step.endPeek);
        QVERIFY(!machine.isPeeking());
        QCOMPARE(machine.nextDelay(), std::nullopt);
    }

    void resetWhileAwaitingTheDropEndsThePeek()
    {
        MetaHold machine = hold(std::nullopt, 400ms);
        machine.metaPressed(true);
        machine.delayPassed(true);
        machine.metaReleased(true);
        QCOMPARE(machine.reset(), (MetaHoldStep {.endPeek = true}));
        QVERIFY(!machine.isPeeking());
        QCOMPARE(machine.reset(), MetaHoldStep {});
    }

    void aDragEndFinishesTheAwaitedPeek()
    {
        MetaHold machine = hold(std::nullopt, 400ms);
        machine.metaPressed(true);
        machine.delayPassed(true);
        machine.metaReleased(true);
        QCOMPARE(machine.dragEnded(), (MetaHoldStep {.endPeek = true}));
        QVERIFY(!machine.isPeeking());
    }

    void aShownMinimapWithACancelledPeekHasNoNextDelay()
    {
        MetaHold machine = hold(200ms, 500ms);
        machine.metaPressed(false);
        QVERIFY(machine.delayPassed(true).showMinimap);
        QVERIFY(machine.isMinimapShown());
        QCOMPARE(machine.nextDelay(), std::nullopt);
    }
};

QTEST_APPLESS_MAIN(TestLayoutMetaHoldEdges)
#include "test_layout_meta_hold_edges.moc"
