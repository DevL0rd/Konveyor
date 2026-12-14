#include "helpers.h"

#include "layout/workspace/workspace.h"

#include <ranges>

using namespace LayoutTest;

namespace
{

using Places = QList<std::pair<int, int>>;

struct Parked
{
    Layout::WindowId id = 0;
    Layout::RestorePlacement placement;
};

void focusWorkspace(Fixture &fixture, int index)
{
    fixture.perform(QStringLiteral("focus-workspace"), {QString::number(index)});
    fixture.advance(1000);
}

QList<Layout::WindowId> addOnWorkspaces(Fixture &fixture, const QList<int> &windowsPerWorkspace)
{
    QList<Layout::WindowId> ids;
    int index = fixture.engine().workspaceStates().first().isActive ? 1 : 2;
    for (const int count : windowsPerWorkspace) {
        focusWorkspace(fixture, index++);
        for (int window = 0; window < count; ++window) {
            ids.append(fixture.add(QStringLiteral("app")));
        }
    }
    return ids;
}

QList<Layout::WindowId> addOnSecondOutput(Fixture &fixture, const QList<int> &windowsPerWorkspace)
{
    fixture.addOutput(QStringLiteral("DP-2"), QRectF(1920, 0, 1920, 1080));
    fixture.engine().focusOutput(QStringLiteral("DP-2"));
    return addOnWorkspaces(fixture, windowsPerWorkspace);
}

QList<Parked> park(Fixture &fixture, const QList<Layout::WindowId> &ids)
{
    QList<Parked> parked;
    for (const Layout::WindowId id : ids | std::views::reverse) {
        Layout::RestorePlacement placement = fixture.engine().placementOf(id).value();
        placement.revivesWorkspace = true;
        parked.prepend({id, placement});
        fixture.remove(id);
        fixture.advance(1000);
    }
    return parked;
}

void bringBack(Fixture &fixture, const QList<Parked> &parked)
{
    for (const Parked &window : parked) {
        fixture.engine().addWindow(
            window.id, makeWindow(QStringLiteral("app")), QString(), Layout::ActivationPolicy::NoFocus, window.placement);
        fixture.settle();
    }
}

Places places(Fixture &fixture, const QList<Layout::WindowId> &ids)
{
    Places result;
    for (const Layout::WindowId id : ids) {
        const Layout::WindowState state = fixture.state(id);
        result.append({state.workspaceIndex, state.columnIndex});
    }
    return result;
}

}

class TestLayoutRestoreWorkspaces : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void windowsReturnToTheirOwnWorkspaces_data()
    {
        QTest::addColumn<bool>("emptyAboveFirst");
        QTest::addColumn<int>("activeWorkspace");
        for (const bool above : {false, true}) {
            for (int active = 1; active <= 4; ++active) {
                QTest::addRow("empty above %d, leaving from %d", int(above), active) << above << active;
            }
        }
    }

    void windowsReturnToTheirOwnWorkspaces()
    {
        QFETCH(bool, emptyAboveFirst);
        QFETCH(int, activeWorkspace);
        Config::Config config = instantConfig();
        config.layout.emptyWorkspaceAboveFirst = emptyAboveFirst;
        Fixture fixture(config);
        const QList<Layout::WindowId> home = addOnWorkspaces(fixture, {1, 2, 1});
        const Places homePlaces = places(fixture, home);
        focusWorkspace(fixture, activeWorkspace);

        const QList<Parked> parkedHome = park(fixture, home);
        const QList<Layout::WindowId> other {fixture.add(QStringLiteral("app"))};
        const Places otherPlaces = places(fixture, other);
        const QList<Parked> parkedOther = park(fixture, other);
        bringBack(fixture, parkedHome);
        QCOMPARE(places(fixture, home), homePlaces);
        VERIFY_INVARIANTS(fixture);

        const QList<Parked> parkedAgain = park(fixture, home);
        bringBack(fixture, parkedOther);
        QCOMPARE(places(fixture, other), otherPlaces);
        const QList<Parked> parkedOtherAgain = park(fixture, other);
        bringBack(fixture, parkedAgain);
        QCOMPARE(places(fixture, home), homePlaces);
        VERIFY_INVARIANTS(fixture);
    }

    void aWindowOnEveryActivityKeepsItsWorkspaceBetweenTheOthers()
    {
        Fixture fixture;
        const QList<Layout::WindowId> ids = addOnWorkspaces(fixture, {1, 1, 1});
        const Places before = places(fixture, ids);
        const QList<Parked> parked = park(fixture, {ids[0], ids[2]});
        bringBack(fixture, parked);
        QCOMPARE(places(fixture, ids), before);
        VERIFY_INVARIANTS(fixture);
    }

    void windowsReturnToTheirOwnOutput()
    {
        Fixture fixture;
        const QList<Layout::WindowId> ids = addOnSecondOutput(fixture, {1, 1});
        const Places before = places(fixture, ids);
        const QList<Parked> parked = park(fixture, ids);
        fixture.engine().focusOutput(QStringLiteral("DP-1"));
        bringBack(fixture, parked);
        QCOMPARE(places(fixture, ids), before);
        QCOMPARE(fixture.state(ids[1]).output, QStringLiteral("DP-2"));
        VERIFY_INVARIANTS(fixture);
    }

    void withoutRevivalARemovedWorkspaceStaysRemoved()
    {
        Fixture fixture;
        const QList<Layout::WindowId> ids = addOnWorkspaces(fixture, {1, 1});
        QList<Parked> parked = park(fixture, {ids[1]});
        parked[0].placement.revivesWorkspace = false;
        focusWorkspace(fixture, 1);
        bringBack(fixture, parked);
        QCOMPARE(fixture.state(ids[1]).workspaceIndex, fixture.state(ids[0]).workspaceIndex);
        VERIFY_INVARIANTS(fixture);
    }

    void atTheWorkspaceLimitNoOtherWorkspaceLosesItsIdentity()
    {
        Fixture fixture;
        const QList<Layout::WindowId> ids = addOnWorkspaces(fixture, {1, 1, 1});
        QList<Parked> parked = park(fixture, {ids[0]});
        focusWorkspace(fixture, 1);
        const int limit = fixture.engine().workspaceStates().size();
        fixture.engine().setMaxWorkspaces(limit);
        const Layout::WorkspaceId secondBefore = fixture.state(ids[1]).workspace;
        const Layout::WorkspaceId thirdBefore = fixture.state(ids[2]).workspace;
        bringBack(fixture, parked);
        QCOMPARE(fixture.state(ids[1]).workspace, secondBefore);
        QCOMPARE(fixture.state(ids[2]).workspace, thirdBefore);
        QVERIFY(fixture.engine().workspaceStates().size() <= limit);
        QVERIFY(fixture.engine().hasWindow(ids[0]));
        VERIFY_INVARIANTS(fixture);
    }

    void aGoneOutputPlacesTheWindowNormally()
    {
        Fixture fixture;
        const QList<Layout::WindowId> ids = addOnSecondOutput(fixture, {1, 1});
        const QList<Parked> parked = park(fixture, {ids[1]});
        fixture.removeOutput(QStringLiteral("DP-2"));
        bringBack(fixture, parked);
        QVERIFY(fixture.engine().hasWindow(ids[1]));
        QCOMPARE(fixture.state(ids[1]).output, QStringLiteral("DP-1"));
        VERIFY_INVARIANTS(fixture);
    }

    void fixedWorkspacesKeepTheirPlaceWithoutRevival()
    {
        Config::Config config = instantConfig();
        config.layout.fixedWorkspaceCount = 3;
        Fixture fixture(config);
        const QList<Layout::WindowId> ids = addOnWorkspaces(fixture, {1, 1, 1});
        const Places before = places(fixture, ids);
        const QList<Parked> parked = park(fixture, ids);
        bringBack(fixture, parked);
        QCOMPARE(places(fixture, ids), before);
        QCOMPARE(fixture.engine().workspaceStates().size(), 3);
        VERIFY_INVARIANTS(fixture);
    }

    void windowsHandedOverWithAFreshWorkspaceIdShareOneRevivedWorkspace()
    {
        Fixture fixture;
        const QList<Layout::WindowId> ids = addOnWorkspaces(fixture, {2, 1});
        const Places before = places(fixture, ids);
        QList<Parked> parked = park(fixture, ids);
        const Layout::WorkspaceId fresh = Layout::Workspace::reserveId();
        for (Parked &window : parked) {
            window.placement.workspace
                = window.placement.slot->index == parked[0].placement.slot->index ? fresh : Layout::Workspace::reserveId();
        }
        bringBack(fixture, parked);
        QCOMPARE(places(fixture, ids), before);
        QCOMPARE(fixture.state(ids[0]).workspace, fixture.state(ids[1]).workspace);
        VERIFY_INVARIANTS(fixture);
    }
};

QTEST_GUILESS_MAIN(TestLayoutRestoreWorkspaces)
#include "test_layout_restoreworkspaces.moc"
