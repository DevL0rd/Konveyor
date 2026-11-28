#include "helpers.h"

using namespace LayoutTest;

namespace
{

const QString Primary = QStringLiteral("DP-1");

struct Stacked
{
    Fixture fixture;
    Layout::WindowId first = fixture.add(QStringLiteral("a"));
    Layout::WindowId second = fixture.add(QStringLiteral("b"));

    explicit Stacked(const Config::Config &config = instantConfig())
        : fixture(config)
    {
        fixture.perform(QStringLiteral("move-column-to-workspace-down"), {}, {});
    }

    Layout::WorkspaceStack stack(const QString &output = Primary)
    {
        for (const Layout::WorkspaceStack &candidate : fixture.engine().workspaceStacks()) {
            if (candidate.output == output) {
                return candidate;
            }
        }
        return {};
    }
};

}

class TestLayoutEngineStack : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void theStackListsEveryWorkspaceOfEveryOutputInOrder()
    {
        Fixture fixture;
        fixture.addOutput(QStringLiteral("DP-2"), QRectF(1920, 0, 1280, 720));
        fixture.add(QStringLiteral("a"));
        const QList<Layout::WorkspaceStack> stacks = fixture.engine().workspaceStacks();
        QCOMPARE(stacks.size(), 2);
        QCOMPARE(stacks.at(0).output, Primary);
        QCOMPARE(stacks.at(1).output, QStringLiteral("DP-2"));
        QCOMPARE(stacks.at(1).geometry, QRectF(1920, 0, 1280, 720));
        QCOMPARE(stacks.at(1).workArea, QRectF(1920, 0, 1280, 720));
        for (const Layout::WorkspaceStack &stack : stacks) {
            QVERIFY(!stack.workspaces.isEmpty());
            for (int index = 0; index < stack.workspaces.size(); ++index) {
                QCOMPARE(stack.workspaces.at(index).index, index + 1);
            }
        }
    }

    void theStackMatchesTheWorkspaceStates()
    {
        Stacked rig;
        const Layout::WorkspaceStack stack = rig.stack();
        const QList<Layout::WorkspaceState> states = rig.fixture.engine().workspaceStates();
        QList<Layout::WorkspaceState> onOutput;
        for (const Layout::WorkspaceState &state : states) {
            if (state.output == Primary) {
                onOutput.append(state);
            }
        }
        QCOMPARE(stack.workspaces.size(), onOutput.size());
        for (int index = 0; index < onOutput.size(); ++index) {
            QCOMPARE(stack.workspaces.at(index).id, onOutput.at(index).id);
            QCOMPARE(stack.workspaces.at(index).index, onOutput.at(index).index);
            QCOMPARE(stack.workspaces.at(index).isActive, onOutput.at(index).isActive);
            QCOMPARE(stack.workspaces.at(index).name, onOutput.at(index).name);
            if (onOutput.at(index).isActive) {
                QCOMPARE(stack.activeIndex, onOutput.at(index).index);
            }
        }
    }

    void everyWindowIsListedOnTheWorkspaceThatHoldsIt()
    {
        Stacked rig;
        const Layout::WorkspaceStack stack = rig.stack();
        QCOMPARE(rig.fixture.engine().workspaceStacks().size(), 1);
        for (const Layout::WindowId window : {rig.first, rig.second}) {
            int holders = 0;
            for (const Layout::StackWorkspace &workspace : stack.workspaces) {
                if (workspace.windows.contains(window)) {
                    holders += 1;
                    QCOMPARE(workspace.id, rig.fixture.state(window).workspace);
                    QVERIFY(!workspace.isEmpty);
                }
            }
            QCOMPARE(holders, 1);
        }
    }

    void emptyWorkspacesAreMarkedAndHoldNoWindows()
    {
        Stacked rig;
        int empties = 0;
        for (const Layout::StackWorkspace &workspace : rig.stack().workspaces) {
            QCOMPARE(workspace.isEmpty, workspace.windows.isEmpty());
            empties += workspace.isEmpty ? 1 : 0;
        }
        QVERIFY(empties >= 1);
    }

    void floatingWindowsAreListedToo()
    {
        Fixture fixture;
        const Layout::WindowId tiled = fixture.add(QStringLiteral("a"));
        const Layout::WindowId floating = fixture.add(QStringLiteral("b"));
        QVERIFY(fixture.perform(QStringLiteral("toggle-window-floating")).ok);
        QVERIFY(fixture.state(floating).isFloating);
        const Layout::WorkspaceStack stack = fixture.engine().workspaceStacks().first();
        QVERIFY(stack.workspaces.first().windows.contains(tiled));
        QVERIFY(stack.workspaces.first().windows.contains(floating));
    }

    void theHeightWithGapIsTheMonitorsWorkspaceStep()
    {
        Fixture fixture;
        fixture.add(QStringLiteral("a"));
        const Layout::WorkspaceStack stack = fixture.engine().workspaceStacks().first();
        QCOMPARE(stack.heightWithGap, 1080.0 + 108.0);
    }

    void realOriginsFollowTheOutputWhenWorkspacesMoveWithTheirWindows()
    {
        Stacked rig(linearAnimationConfig());
        rig.fixture.advanceInSteps(1000);
        const Layout::WorkspaceStack stack = rig.stack();
        QCOMPARE(stack.workspaces.size(), rig.fixture.engine().workspaceStacks().first().workspaces.size());
        const double step = stack.heightWithGap;
        for (const Layout::StackWorkspace &workspace : stack.workspaces) {
            const double expected = (static_cast<double>(workspace.index - 1) - stack.position) * step;
            QCOMPARE(workspace.realOrigin.x(), 0.0);
            QVERIFY2(std::abs(workspace.realOrigin.y() - expected) <= 1.0, qPrintable(QString::number(workspace.realOrigin.y())));
        }
    }

    void realOriginsOnASecondOutputIncludeItsPosition()
    {
        Fixture fixture;
        fixture.addOutput(QStringLiteral("DP-2"), QRectF(1920, 100, 1280, 720));
        for (const Layout::WorkspaceStack &stack : fixture.engine().workspaceStacks()) {
            for (const Layout::StackWorkspace &workspace : stack.workspaces) {
                QCOMPARE(workspace.realOrigin.x(), stack.geometry.left());
            }
        }
        const Layout::WorkspaceStack second = fixture.engine().workspaceStacks().at(1);
        QCOMPARE(second.workspaces.first().realOrigin.y(), 100.0 - second.position * second.heightWithGap);
    }

    void withNativeDesktopPresentationEveryWorkspaceSharesTheOutputOrigin()
    {
        Stacked rig;
        rig.fixture.engine().setNativeDesktopPresentation(true);
        const Layout::WorkspaceStack stack = rig.stack();
        QVERIFY(stack.workspaces.size() >= 2);
        for (const Layout::StackWorkspace &workspace : stack.workspaces) {
            QCOMPARE(workspace.realOrigin, stack.geometry.topLeft());
        }
    }

    void theLivePositionFollowsAWorkspaceSwitch()
    {
        Stacked rig(linearAnimationConfig(200));
        rig.fixture.advanceInSteps(500);
        QVERIFY(rig.fixture.engine().activateWorkspaceInstant(Primary, 2));
        QVERIFY(rig.fixture.perform(QStringLiteral("focus-workspace-up")).ok);
        rig.fixture.advance(100);
        const Layout::WorkspaceStack moving = rig.stack();
        QVERIFY(moving.position > 0.0);
        QVERIFY(moving.position < 1.0);
        rig.fixture.advanceInSteps(500);
        const Layout::WorkspaceStack rest = rig.stack();
        QCOMPARE(rest.activeIndex, 1);
        QCOMPARE(rest.position, 0.0);
    }

    void activatingInstantlyMakesTheWorkspaceActiveWithoutATransition()
    {
        Stacked rig(linearAnimationConfig(200));
        rig.fixture.advanceInSteps(500);
        const int from = rig.stack().activeIndex;
        const int target = from == 1 ? 2 : 1;
        QVERIFY(rig.fixture.engine().activateWorkspaceInstant(Primary, target));
        const Layout::WorkspaceStack stack = rig.stack();
        QCOMPARE(stack.activeIndex, target);
        QCOMPARE(stack.position, static_cast<double>(target - 1));
        QVERIFY(!rig.fixture.engine().isAnimating());
        VERIFY_INVARIANTS(rig.fixture);
    }

    void activatingInstantlyDuringATransitionEndsIt()
    {
        Stacked rig(linearAnimationConfig(400));
        rig.fixture.advanceInSteps(800);
        QVERIFY(rig.fixture.engine().activateWorkspaceInstant(Primary, 2));
        QVERIFY(rig.fixture.perform(QStringLiteral("focus-workspace-up")).ok);
        rig.fixture.advance(100);
        QVERIFY(rig.fixture.engine().isAnimating());
        QVERIFY(rig.fixture.engine().activateWorkspaceInstant(Primary, 2));
        QVERIFY(!rig.fixture.engine().isAnimating());
        QCOMPARE(rig.stack().position, static_cast<double>(rig.stack().activeIndex - 1));
    }

    void activatingInstantlyKeepsThePreviousWorkspaceForBackAndForth()
    {
        Stacked rig;
        const int from = rig.stack().activeIndex;
        const int target = from == 1 ? 2 : 1;
        QVERIFY(rig.fixture.engine().activateWorkspaceInstant(Primary, target));
        QVERIFY(rig.fixture.perform(QStringLiteral("focus-workspace-previous")).ok);
        QCOMPARE(rig.stack().activeIndex, from);
    }

    void activatingInstantlyRefusesAnUnknownOutputOrIndex()
    {
        Stacked rig;
        const int active = rig.stack().activeIndex;
        QVERIFY(!rig.fixture.engine().activateWorkspaceInstant(QStringLiteral("HDMI-9"), 1));
        QVERIFY(!rig.fixture.engine().activateWorkspaceInstant(Primary, 0));
        QVERIFY(!rig.fixture.engine().activateWorkspaceInstant(Primary, 99));
        QCOMPARE(rig.stack().activeIndex, active);
    }

    void whileTheOverviewIsShownWorkspaceSwitchesAreInstant()
    {
        Stacked rig(linearAnimationConfig(400));
        rig.fixture.advanceInSteps(800);
        QVERIFY(rig.fixture.engine().activateWorkspaceInstant(Primary, 2));
        rig.fixture.engine().setOverviewShown(true);
        QVERIFY(rig.fixture.perform(QStringLiteral("focus-workspace-up")).ok);
        QVERIFY(!rig.fixture.engine().isWorkspaceTransitioning());
        QCOMPARE(rig.stack().activeIndex, 1);
        QCOMPARE(rig.stack().position, 0.0);
        rig.fixture.engine().setOverviewShown(false);
        QVERIFY(rig.fixture.perform(QStringLiteral("focus-workspace-down")).ok);
        rig.fixture.advance(100);
        QVERIFY(rig.fixture.engine().isWorkspaceTransitioning());
    }

    void aDragAimedAtAnotherWorkspaceDropsThereWithNativePresentation()
    {
        Stacked rig;
        rig.fixture.engine().setNativeDesktopPresentation(true);
        QVERIFY(rig.fixture.engine().activateWorkspaceInstant(Primary, 1));
        const Layout::WindowId dragged = rig.fixture.state(rig.first).workspace == rig.stack().workspaces.at(0).id ? rig.first : rig.second;
        const Layout::WorkspaceId target = rig.stack().workspaces.at(1).id;
        QVERIFY(rig.fixture.state(dragged).workspace != target);
        const QPointF start = rig.fixture.frame(dragged).center();
        QVERIFY(rig.fixture.engine().beginWindowDrag(dragged, start));
        rig.fixture.engine().updateWindowDrag(start + QPointF(200, 200), Primary);
        rig.fixture.engine().setWindowDragWorkspace(target);
        rig.fixture.engine().endWindowDrag();
        QCOMPARE(rig.fixture.state(dragged).workspace, target);
        VERIFY_INVARIANTS(rig.fixture);
    }

    void aTransitionThatHasFinishedNoLongerCountsAsRunning()
    {
        Stacked rig;
        QVERIFY(!rig.fixture.engine().isWorkspaceTransitioning());
    }

    void activatingInstantlyFocusesTheOutput()
    {
        Fixture fixture;
        fixture.addOutput(QStringLiteral("DP-2"), QRectF(1920, 0, 1920, 1080));
        fixture.engine().focusOutput(Primary);
        QVERIFY(fixture.engine().activateWorkspaceInstant(QStringLiteral("DP-2"), 1));
        QCOMPARE(fixture.engine().focusedOutput(), std::optional(QStringLiteral("DP-2")));
    }
};

QTEST_MAIN(TestLayoutEngineStack)
#include "test_layout_enginestack.moc"
