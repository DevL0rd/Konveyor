#include "configtesthelpers.h"

#include <QTest>

using namespace Konveyor::Config;
using namespace Konveyor::Config::Testing;

namespace
{

void verifyValid(const QString &text)
{
    QVERIFY2(loadString(text, QStringLiteral("config.kdl")).has_value(), qPrintable(text));
}

void verifyInvalid(const QString &text)
{
    const QString message = failure(text);
    QVERIFY2(message.startsWith(QStringLiteral("2:")), qPrintable(message));
}

void verifyRange(const QString &text, bool valid)
{
    if (valid) {
        verifyValid(text);
    } else {
        verifyInvalid(text);
    }
}

}

class TestConfigOverview : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void defaults();
    void overviewKeys();
    void overviewToggle();
    void overviewRanges_data();
    void overviewRanges();
    void zoomKeys();
    void zoomRanges_data();
    void zoomRanges();
    void minimapKeys();
    void minimapRanges_data();
    void minimapRanges();
    void minimapDelayMustNotExceedThePeekDelay();
    void minimapDelayIsNotCheckedWhileTheMinimapIsOff();
    void minimapDelayIsNotCheckedWhileThePeekIsOff();
    void pinchTakesZoomAndOff();
    void pinchRejectsTheOldToggleOverview();
    void overviewZoomAnimation();
    void focusRingTransition();
    void shippedConfigCarriesTheOverviewKeys();
};

void TestConfigOverview::defaults()
{
    const Config config = parsed(QString());
    QCOMPARE(config.overview, Overview {});
    QCOMPARE(config.minimap, Minimap {});
    QCOMPARE(config.zoom, Zoom {});
    QCOMPARE(config.overview.backdropDim, 0.2);
    QCOMPARE(config.minimap.delayMs, 200);
    QCOMPARE(config.minimap.maxWidth, 0.3);
    QCOMPARE(config.minimap.workspaces, MinimapWorkspaces::Current);
    QCOMPARE(config.gestures.touchpad.pinch, PinchAction::Zoom);
    QCOMPARE(config.gestures.touchscreen.pinch, PinchAction::Zoom);
    QCOMPARE(config.layout.focusRingTransition, FocusRingTransition::Ride);
}

void TestConfigOverview::overviewKeys()
{
    const Config config = parsed(QStringLiteral("overview {\n backdrop-dim 0.7\n offscreen-indicators false\n}\n"));
    QCOMPARE(config.overview, (Overview {true, 0.7, false}));
}

void TestConfigOverview::overviewToggle()
{
    QVERIFY(!parsed(QStringLiteral("overview { off; }\n")).overview.enabled);
    QVERIFY(parsed(QStringLiteral("overview { on; }\n")).overview.enabled);
    QVERIFY(parsed(QStringLiteral("overview { backdrop-dim 0.4; }\n")).overview.enabled);
    QVERIFY(mustFail(QStringLiteral("overview {\n on\n off\n}\n")).message.contains(QStringLiteral("cannot use both")));
    QVERIFY(mustFail(QStringLiteral("overview 1\n")).message.length() > 0);
    QVERIFY(mustFail(QStringLiteral("overview {\n unknown 1\n}\n")).message.contains(QStringLiteral("unknown")));
    for (const char *removed : {"zoom 0.5", "card-gap 48", "card-radius 12"}) {
        QVERIFY(mustFail(QStringLiteral("overview {\n %1\n}\n").arg(QLatin1String(removed)))
                .message.contains(QStringLiteral("unexpected node")));
    }
}

void TestConfigOverview::overviewRanges_data()
{
    QTest::addColumn<QString>("key");
    QTest::addColumn<QString>("value");
    QTest::addColumn<bool>("valid");
    QTest::newRow("dim zero") << "backdrop-dim" << "0" << true;
    QTest::newRow("dim one") << "backdrop-dim" << "1" << true;
    QTest::newRow("dim above") << "backdrop-dim" << "1.1" << false;
    QTest::newRow("dim negative") << "backdrop-dim" << "-0.1" << false;
}

void TestConfigOverview::overviewRanges()
{
    QFETCH(QString, key);
    QFETCH(QString, value);
    QFETCH(bool, valid);
    verifyRange(QStringLiteral("overview {\n %1 %2\n}\n").arg(key, value), valid);
}

void TestConfigOverview::zoomKeys()
{
    const Config config = parsed(QStringLiteral("zoom {\n touchpad-speed 0.01\n magnifier false\n}\n"));
    QCOMPARE(config.zoom, (Zoom {false, 0.01}));
    QVERIFY(parsed(QStringLiteral("zoom { magnifier true; }\n")).zoom.magnifier);
    QVERIFY(mustFail(QStringLiteral("zoom {\n step 1.2\n}\n")).message.length() > 0);
}

void TestConfigOverview::zoomRanges_data()
{
    QTest::addColumn<QString>("value");
    QTest::addColumn<bool>("valid");
    QTest::newRow("low edge") << "0.0005" << true;
    QTest::newRow("high edge") << "0.05" << true;
    QTest::newRow("below") << "0.0004" << false;
    QTest::newRow("above") << "0.06" << false;
}

void TestConfigOverview::zoomRanges()
{
    QFETCH(QString, value);
    QFETCH(bool, valid);
    verifyRange(QStringLiteral("zoom {\n touchpad-speed %1\n}\n").arg(value), valid);
}

void TestConfigOverview::minimapKeys()
{
    const Config config = parsed(QStringLiteral(
        "minimap {\n delay-ms 150\n size 0.3\n max-width 0.5\n workspaces \"all\"\n windows \"outlines\"\n shortcut-hint false\n}\n"));
    QCOMPARE(config.minimap, (Minimap {true, 150, 0.3, 0.5, MinimapWorkspaces::All, MinimapWindows::Outlines, false}));
    QCOMPARE(parsed(QStringLiteral("minimap { workspaces \"adjacent\"; }\n")).minimap.workspaces, MinimapWorkspaces::Adjacent);
    QCOMPARE(parsed(QStringLiteral("minimap { workspaces \"current\"; }\n")).minimap.workspaces, MinimapWorkspaces::Current);
    QVERIFY(mustFail(QStringLiteral("minimap {\n workspaces \"some\"\n}\n")).message.length() > 0);
    QVERIFY(!parsed(QStringLiteral("minimap { off; }\n")).minimap.enabled);
    QVERIFY(parsed(QStringLiteral("minimap { windows \"live\"; }\n")).minimap.enabled);
    QVERIFY(mustFail(QStringLiteral("minimap {\n on\n off\n}\n")).message.contains(QStringLiteral("cannot use both")));
    QVERIFY(mustFail(QStringLiteral("minimap {\n windows \"flat\"\n}\n")).message.length() > 0);
}

void TestConfigOverview::minimapRanges_data()
{
    QTest::addColumn<QString>("key");
    QTest::addColumn<QString>("value");
    QTest::addColumn<bool>("valid");
    QTest::newRow("delay zero") << "delay-ms" << "0" << true;
    QTest::newRow("delay negative") << "delay-ms" << "-1" << false;
    QTest::newRow("delay fraction") << "delay-ms" << "10.5" << false;
    QTest::newRow("size low edge") << "size" << "0.05" << true;
    QTest::newRow("size high edge") << "size" << "0.5" << true;
    QTest::newRow("size below") << "size" << "0.04" << false;
    QTest::newRow("size above") << "size" << "0.6" << false;
    QTest::newRow("max width low edge") << "max-width" << "0.1" << true;
    QTest::newRow("max width high edge") << "max-width" << "1" << true;
    QTest::newRow("max width below") << "max-width" << "0.05" << false;
    QTest::newRow("max width above") << "max-width" << "1.2" << false;
}

void TestConfigOverview::minimapRanges()
{
    QFETCH(QString, key);
    QFETCH(QString, value);
    QFETCH(bool, valid);
    verifyRange(QStringLiteral("minimap {\n %1 %2\n}\n").arg(key, value), valid);
}

void TestConfigOverview::minimapDelayMustNotExceedThePeekDelay()
{
    const QString message = failure(QStringLiteral("minimap {\n delay-ms 400\n}\nexperiments { peek-desktop { on; delay-ms 300; }; }\n"));
    QVERIFY2(message.startsWith(QStringLiteral("2:")), qPrintable(message));
    QVERIFY(message.contains(QStringLiteral("minimap delay-ms (400)")));
    QVERIFY(message.contains(QStringLiteral("peek-desktop delay-ms (300)")));

    const QString peekFirst = failure(QStringLiteral("experiments { peek-desktop { on; delay-ms 100; }; }\nminimap {\n size 0.2\n}\n"));
    QVERIFY2(peekFirst.startsWith(QStringLiteral("1:")), qPrintable(peekFirst));
    QVERIFY(peekFirst.contains(QStringLiteral("minimap delay-ms (200)")));

    const Config equal = parsed(QStringLiteral("minimap { delay-ms 300; }\nexperiments { peek-desktop { on; delay-ms 300; }; }\n"));
    QCOMPARE(equal.minimap.delayMs, 300);
}

void TestConfigOverview::minimapDelayIsNotCheckedWhileTheMinimapIsOff()
{
    const Config config = parsed(QStringLiteral("minimap { off; delay-ms 900; }\n"));
    QVERIFY(!config.minimap.enabled);
    QCOMPARE(config.minimap.delayMs, 900);
}

void TestConfigOverview::minimapDelayIsNotCheckedWhileThePeekIsOff()
{
    const Config config = parsed(QStringLiteral("minimap { delay-ms 900; }\nexperiments { peek-desktop { off; delay-ms 300; }; }\n"));
    QVERIFY(config.minimap.enabled);
    QVERIFY(!config.experiments.peekDesktop.enabled);
    QCOMPARE(config.minimap.delayMs, 900);
}

void TestConfigOverview::pinchTakesZoomAndOff()
{
    const Config config = parsed(QStringLiteral("gestures {\n touchpad { pinch \"off\"; }\n touchscreen { pinch \"zoom\"; }\n}\n"));
    QCOMPARE(config.gestures.touchpad.pinch, PinchAction::Off);
    QCOMPARE(config.gestures.touchscreen.pinch, PinchAction::Zoom);
}

void TestConfigOverview::pinchRejectsTheOldToggleOverview()
{
    const QString message = failure(QStringLiteral("gestures {\n touchpad {\n pinch \"toggle-overview\"\n }\n}\n"));
    QVERIFY2(message.startsWith(QStringLiteral("3:")), qPrintable(message));
}

void TestConfigOverview::overviewZoomAnimation()
{
    const Config defaults = parsed(QString());
    QVERIFY(defaults.animations.overviewZoom.enabled);
    const auto spring = std::get<SpringParams>(defaults.animations.overviewZoom.kind);
    QCOMPARE(spring.dampingRatio, 1.0);
    QCOMPARE(spring.stiffness, 700.0);

    const Config custom
        = parsed(QStringLiteral("animations { overview-zoom { spring damping-ratio=0.8 stiffness=500 epsilon=0.001; }; }\n"));
    const auto tuned = std::get<SpringParams>(custom.animations.overviewZoom.kind);
    QCOMPARE(tuned.dampingRatio, 0.8);
    QCOMPARE(tuned.stiffness, 500.0);

    const Config off = parsed(QStringLiteral("animations { overview-zoom { off; }; }\n"));
    QVERIFY(!off.animations.overviewZoom.enabled);
    QVERIFY(std::holds_alternative<SpringParams>(off.animations.overviewZoom.kind));

    const Config eased = parsed(QStringLiteral("animations { overview-zoom { duration-ms 200; }; }\n"));
    QCOMPARE(std::get<EasingParams>(eased.animations.overviewZoom.kind).durationMs, 200.0);
    QVERIFY(std::holds_alternative<SpringParams>(eased.animations.workspaceSwitch.kind));
}

void TestConfigOverview::focusRingTransition()
{
    QCOMPARE(parsed(QStringLiteral("layout { focus-ring-transition \"crossfade\"; }\n")).layout.focusRingTransition,
        FocusRingTransition::Crossfade);
    QCOMPARE(
        parsed(QStringLiteral("layout { focus-ring-transition \"delayed\"; }\n")).layout.focusRingTransition, FocusRingTransition::Delayed);
    QVERIFY(mustFail(QStringLiteral("layout { focus-ring-transition \"slide\"; }\n")).message.length() > 0);
    const Config perOutput = parsed(QStringLiteral("output \"DP-1\" {\n layout { focus-ring-transition \"delayed\"; }\n}\n"));
    QCOMPARE(perOutput.layout.focusRingTransition, FocusRingTransition::Ride);
}

void TestConfigOverview::shippedConfigCarriesTheOverviewKeys()
{
    QFile file(QStringLiteral(KONVEYOR_SOURCE_DIR "/data/default-config.kdl"));
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto loaded = loadString(QString::fromUtf8(file.readAll()), QStringLiteral("default-config.kdl"));
    QVERIFY2(loaded.has_value(), qPrintable(loaded ? QString() : loaded.error().toString()));
    const Config &config = loaded->config;
    QCOMPARE(config.overview, Overview {});
    QCOMPARE(config.minimap, Minimap {});
    QCOMPARE(config.zoom, Zoom {});
    QCOMPARE(config.layout.focusRingTransition, FocusRingTransition::Ride);
    QCOMPARE(config.gestures.touchpad.pinch, PinchAction::Zoom);
    const auto bind = std::ranges::find_if(config.binds, [](const Bind &candidate) {
        return candidate.action.name == QStringLiteral("toggle-overview") && candidate.keyText == QStringLiteral("W");
    });
    QVERIFY(bind != config.binds.end());
}

QTEST_MAIN(TestConfigOverview)
#include "test_config_overview.moc"
