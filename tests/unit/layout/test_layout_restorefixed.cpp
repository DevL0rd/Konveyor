#include "helpers.h"

using namespace LayoutTest;

namespace
{

const QString Primary = QStringLiteral("DP-1");

Layout::RestorePlacement vanishedWorkspace(const QString &output)
{
    Layout::RestorePlacement placement;
    placement.workspace = 424242;
    placement.slot = Layout::WorkspaceSlot {output, 1};
    placement.revivesWorkspace = true;
    return placement;
}

}

class TestLayoutRestoreFixed : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void aFixedWorkspaceCountCannotReviveAVanishedWorkspace()
    {
        Config::Config config = instantConfig();
        config.layout.fixedWorkspaceCount = 3;
        Fixture fixture(config);
        const std::size_t before = fixture.engine().workspaceStates().size();
        QCOMPARE(before, std::size_t(3));
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("could not bring back workspace 424242")));
        fixture.engine().addWindow(
            500, makeWindow(QStringLiteral("app"), QStringLiteral("app")), QString(), Layout::ActivationPolicy::Focus, vanishedWorkspace(Primary));
        fixture.settle();
        QVERIFY(fixture.engine().hasWindow(500));
        QCOMPARE(fixture.engine().workspaceStates().size(), std::size_t(3));
        QCOMPARE(fixture.focused(), std::optional<Layout::WindowId>(500));
        VERIFY_INVARIANTS(fixture);
    }

    void shrinkingTheFixedCountMergesTheLastEmptyWorkspaceIntoItsNeighbour()
    {
        Config::Config config = instantConfig();
        config.layout.fixedWorkspaceCount = 4;
        Fixture fixture(config);
        QCOMPARE(fixture.engine().workspaceStates().size(), std::size_t(4));
        QVERIFY(fixture.perform(QStringLiteral("focus-workspace"), {QStringLiteral("4")}).ok);
        const Layout::WindowId last = fixture.add(QStringLiteral("app"));
        QVERIFY(fixture.perform(QStringLiteral("focus-workspace"), {QStringLiteral("1")}).ok);
        config.layout.fixedWorkspaceCount = 3;
        fixture.setConfig(config);
        fixture.advance(1000);
        QCOMPARE(fixture.engine().workspaceStates().size(), std::size_t(3));
        QVERIFY(fixture.engine().hasWindow(last));
        QCOMPARE(fixture.state(last).workspaceIndex, 3);
        VERIFY_INVARIANTS(fixture);
    }

    void aVanishedWorkspaceOnAMissingOutputPlacesTheWindowNormally()
    {
        Fixture fixture;
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("cannot bring back workspace 424242")));
        fixture.engine().addWindow(500, makeWindow(QStringLiteral("app"), QStringLiteral("app")), QString(),
            Layout::ActivationPolicy::Focus, vanishedWorkspace(QStringLiteral("HDMI-9")));
        fixture.settle();
        QVERIFY(fixture.engine().hasWindow(500));
        QCOMPARE(fixture.state(500).output, Primary);
        VERIFY_INVARIANTS(fixture);
    }
};

QTEST_GUILESS_MAIN(TestLayoutRestoreFixed)
#include "test_layout_restorefixed.moc"
