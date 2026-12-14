#include "helpers.h"

#include "layout/overview/hints.h"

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

bool containsWindow(const Layout::StackWorkspace &workspace, Layout::WindowId id)
{
    return std::ranges::any_of(workspace.windows, [id](const Layout::StackWindow &window) { return window.id == id; });
}

const Layout::StackWindow &windowOf(const Layout::WorkspaceStack &stack, Layout::WindowId id)
{
    for (const Layout::StackWorkspace &workspace : stack.workspaces) {
        for (const Layout::StackWindow &window : workspace.windows) {
            if (window.id == id) {
                return window;
            }
        }
    }
    Q_UNREACHABLE();
}

const QStringList ReachedActions {QStringLiteral("focus-column-left"), QStringLiteral("focus-column-right"),
    QStringLiteral("focus-column-first"), QStringLiteral("focus-column-last"), QStringLiteral("focus-window-up"),
    QStringLiteral("focus-window-down"), QStringLiteral("focus-window-or-workspace-up"), QStringLiteral("focus-window-or-workspace-down")};

void verifyReachMatchesTheAction(Fixture &fixture, const QString &name)
{
    const std::optional<Layout::FocusReach> reach = fixture.engine().focusReach(Primary);
    QVERIFY(reach.has_value());
    const std::optional<Layout::WindowId> before = fixture.focused();
    const std::optional<Layout::WindowId> predicted = Layout::reachedBy(name, *reach);
    fixture.perform(name);
    if (predicted) {
        QCOMPARE(fixture.focused(), predicted);
        return;
    }
    QVERIFY(fixture.focused() == before || !fixture.focused().has_value());
}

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
                if (containsWindow(workspace, window)) {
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
        QVERIFY(containsWindow(stack.workspaces.first(), tiled));
        QVERIFY(containsWindow(stack.workspaces.first(), floating));
        for (const Layout::StackWindow &window : stack.workspaces.first().windows) {
            QCOMPARE(window.floating, window.id == floating);
        }
    }

    void theTileAreaIsTheWorkAreaInsetByTheGaps()
    {
        Fixture fixture;
        fixture.add(QStringLiteral("a"));
        const Layout::WorkspaceStack stack = fixture.engine().workspaceStacks().first();
        QVERIFY(stack.gap > 0.0);
        QCOMPARE(stack.tileArea,
            QRectF(0, 0, stack.workArea.width(), stack.workArea.height()).adjusted(stack.gap, stack.gap, -stack.gap, -stack.gap));
    }

    void framesAreOutputLocalAndIgnoreTheWorkspaceRenderOffset()
    {
        Stacked rig(linearAnimationConfig());
        rig.fixture.advanceInSteps(1000);
        const Layout::WorkspaceStack stack = rig.stack();
        for (const Layout::WindowId id : {rig.first, rig.second}) {
            const Layout::WindowState state = rig.fixture.state(id);
            const QRectF frame = windowOf(stack, id).frame;
            QCOMPARE(frame.size(), state.renderFrame.size());
            QCOMPARE(frame.x(), state.renderFrame.x());
            QVERIFY(frame.top() >= stack.tileArea.top() - 1.0);
            QVERIFY(frame.bottom() <= stack.tileArea.bottom() + 1.0);
        }
    }

    void hiddenWorkspacesCarryTheFrameTheyHaveWhenActive()
    {
        Stacked rig;
        const Layout::WorkspaceStack before = rig.stack();
        const int active = before.activeIndex;
        const int other = active == 1 ? 2 : 1;
        const Layout::WindowId hidden = rig.fixture.state(rig.first).onActiveWorkspace ? rig.second : rig.first;
        const QRectF listed = windowOf(before, hidden).frame;
        rig.fixture.engine().focusWorkspace(Primary, other);
        rig.fixture.settle();
        QCOMPARE(rig.stack().activeIndex, other);
        QCOMPARE(rig.fixture.state(hidden).renderFrame, listed);
    }

    void aSecondOutputsFramesAreRelativeToItsOrigin()
    {
        Fixture fixture;
        fixture.addOutput(QStringLiteral("DP-2"), QRectF(1920, 100, 1280, 720));
        const Layout::WindowId id = fixture.add(QStringLiteral("a"));
        for (const Layout::WorkspaceStack &stack : fixture.engine().workspaceStacks()) {
            for (const Layout::StackWorkspace &workspace : stack.workspaces) {
                for (const Layout::StackWindow &window : workspace.windows) {
                    QVERIFY(window.frame.left() > -stack.geometry.width());
                    QVERIFY(window.frame.left() < stack.geometry.width());
                    QCOMPARE(window.frame.translated(stack.geometry.topLeft()), fixture.state(window.id).renderFrame);
                }
            }
        }
        QVERIFY(fixture.engine().hasWindow(id));
    }

    void theLivePositionFollowsAWorkspaceSwitch()
    {
        Stacked rig(linearAnimationConfig(200));
        rig.fixture.advanceInSteps(500);
        rig.fixture.engine().focusWorkspace(Primary, 2);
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

    void focusingAWorkspaceMakesItActiveWithoutATransition()
    {
        Stacked rig(linearAnimationConfig(200));
        rig.fixture.advanceInSteps(500);
        const int from = rig.stack().activeIndex;
        const int target = from == 1 ? 2 : 1;
        rig.fixture.engine().focusWorkspace(Primary, target);
        const Layout::WorkspaceStack stack = rig.stack();
        QCOMPARE(stack.activeIndex, target);
        QCOMPARE(stack.position, static_cast<double>(target - 1));
        QVERIFY(!rig.fixture.engine().isAnimating());
        VERIFY_INVARIANTS(rig.fixture);
    }

    void switchingWorkspacesAnimatesLikeAlways()
    {
        Stacked rig(linearAnimationConfig(400));
        rig.fixture.advanceInSteps(800);
        rig.fixture.engine().focusWorkspace(Primary, 2);
        QVERIFY(rig.fixture.perform(QStringLiteral("focus-workspace-up")).ok);
        rig.fixture.advance(100);
        QVERIFY(rig.fixture.engine().isWorkspaceTransitioning());
        QCOMPARE(rig.stack().activeIndex, 1);
    }

    void focusingAWorkspaceKeepsThePreviousWorkspaceForBackAndForth()
    {
        Stacked rig;
        const int from = rig.stack().activeIndex;
        const int target = from == 1 ? 2 : 1;
        rig.fixture.engine().focusWorkspace(Primary, target);
        QVERIFY(rig.fixture.perform(QStringLiteral("focus-workspace-previous")).ok);
        QCOMPARE(rig.stack().activeIndex, from);
    }

    void aDragAimedAtAnotherWorkspaceDropsThereWithNativePresentation()
    {
        Stacked rig;
        rig.fixture.engine().setNativeDesktopPresentation(true);
        rig.fixture.engine().focusWorkspace(Primary, 1);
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

    void theDropHintIsCarriedInWorkspaceCoordinatesOfItsRow()
    {
        Fixture fixture;
        fixture.addOutput(QStringLiteral("DP-2"), QRectF(1920, 0, 1920, 1080));
        const Layout::WindowId dragged = fixture.add(QStringLiteral("dragged"));
        fixture.add(QStringLiteral("kept"));
        QVERIFY(startMove(fixture, dragged, QPointF(300, 300)));
        const std::optional<QRectF> global = fixture.engine().outputStates().constFirst().dropHint;
        QVERIFY(global);
        const Layout::WorkspaceStack stack = fixture.engine().workspaceStacks().constFirst();
        QVERIFY(stack.dropHint);
        QCOMPARE(stack.dropHint->row, stack.activeIndex - 1);
        QCOMPARE(stack.dropHint->frame, global->translated(-stack.geometry.topLeft()));
    }

    void focusingAWorkspaceFocusesTheOutput()
    {
        Fixture fixture;
        fixture.addOutput(QStringLiteral("DP-2"), QRectF(1920, 0, 1920, 1080));
        fixture.engine().focusOutput(Primary);
        fixture.engine().focusWorkspace(QStringLiteral("DP-2"), 1);
        QCOMPARE(fixture.engine().focusedOutput(), std::optional(QStringLiteral("DP-2")));
    }

    void aWindowDraggedOnTheCanvasIsListedInTheRowItIsOver()
    {
        Stacked rig;
        const QList<Layout::StackWorkspace> rows = rig.stack().workspaces;
        const int target = static_cast<int>(rows.indexOf(
            *std::ranges::find_if(rows, [&](const Layout::StackWorkspace &workspace) { return containsWindow(workspace, rig.second); })));
        const QPointF grab = rig.fixture.frame(rig.first).center();
        QVERIFY(rig.fixture.engine().beginWindowDrag(rig.first, grab, Layout::WindowDragOptions {true}));
        rig.fixture.engine().updateWindowDrag(grab + QPointF(400, 100), Primary);
        rig.fixture.engine().setWindowDragWorkspace(rows.at(target).id);
        const Layout::WorkspaceStack stack = rig.stack();
        QVERIFY(stack.dragged.has_value());
        QCOMPARE(stack.dragged->row, target);
        QCOMPARE(stack.dragged->window.id, rig.first);
        QVERIFY(stack.dragged->window.frame.contains(grab + QPointF(400, 100)));
        for (const Layout::StackWorkspace &workspace : stack.workspaces) {
            QVERIFY(!containsWindow(workspace, rig.first));
        }
        rig.fixture.engine().endWindowDrag();
        QVERIFY(!rig.stack().dragged.has_value());
        QCOMPARE(rig.fixture.state(rig.first).workspace, rows.at(target).id);
    }

    void theFocusReachPredictsWhereEachFocusActionLands_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<int>("lefts");
        for (const QString &name : ReachedActions) {
            for (int lefts = 0; lefts < 4; ++lefts) {
                QTest::addRow("%s after %d left", qPrintable(name), lefts) << name << lefts;
            }
        }
    }

    void theFocusReachPredictsWhereEachFocusActionLands()
    {
        QFETCH(QString, name);
        QFETCH(int, lefts);
        Fixture fixture;
        fixture.add(QStringLiteral("a"));
        fixture.perform(QStringLiteral("move-column-to-workspace-up"));
        fixture.add(QStringLiteral("b"));
        addStackedPair(fixture);
        fixture.perform(QStringLiteral("focus-window-up"));
        fixture.add(QStringLiteral("c"));
        for (int step = 0; step < lefts; ++step) {
            fixture.perform(QStringLiteral("focus-column-left"));
        }
        verifyReachMatchesTheAction(fixture, name);
    }

    void theFocusReachCrossesToTheWorkspaceAboveFromTheTopOfAColumn()
    {
        Fixture fixture;
        const Layout::WindowId above = fixture.add(QStringLiteral("a"));
        fixture.perform(QStringLiteral("focus-workspace-down"));
        const Layout::WindowId below = fixture.add(QStringLiteral("b"));
        fixture.perform(QStringLiteral("focus-workspace-up"));
        QCOMPARE(fixture.focused(), std::optional<Layout::WindowId>(above));
        const std::optional<Layout::FocusReach> reach = fixture.engine().focusReach(Primary);
        QVERIFY(reach.has_value());
        QCOMPARE(reach->below, std::optional<Layout::WindowId>(below));
        verifyReachMatchesTheAction(fixture, QStringLiteral("focus-window-or-workspace-down"));
        QCOMPARE(fixture.focused(), std::optional<Layout::WindowId>(below));
        QCOMPARE(fixture.engine().focusReach(QStringLiteral("nowhere")), std::nullopt);
    }
};

QTEST_MAIN(TestLayoutEngineStack)
#include "test_layout_enginestack.moc"
