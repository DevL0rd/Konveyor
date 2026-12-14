#include "striphelpers.h"

using namespace LayoutTest;

class TestLayoutWorkspaceSwipeDevice : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void aWorkspaceSwipeCanOnlyBeEndedByTheDeviceThatStartedIt()
    {
        MonitorKit kit;
        kit.add(0);
        kit.monitor.beginWorkspaceSwipe(true);
        QVERIFY(kit.monitor.updateWorkspaceSwipe(40.0, kit.clock.rawNow(), true).has_value());
        QVERIFY(!kit.monitor.endWorkspaceSwipe(false));
        QVERIFY(kit.monitor.endWorkspaceSwipe(true));
        QVERIFY(!kit.monitor.endWorkspaceSwipe(true));
    }

    void aTouchscreenSwipeIsNotEndedByTheTouchpad()
    {
        MonitorKit kit;
        kit.add(0);
        kit.monitor.beginWorkspaceSwipe(false);
        QVERIFY(!kit.monitor.endWorkspaceSwipe(true));
        QVERIFY(kit.monitor.endWorkspaceSwipe(false));
    }
};

QTEST_MAIN(TestLayoutWorkspaceSwipeDevice)

#include "test_layout_workspaceswipe_device.moc"
