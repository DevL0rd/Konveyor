#include "config/loader.h"
#include "values/configvalues.h"

#include <QTest>

using namespace Konveyor;
using namespace Konveyor::Settings;

class TestSettingsOverviewValues : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void defaults();
    void customized();
    void pinchZoom();
};

void TestSettingsOverviewValues::defaults()
{
    const QVariantMap values = globalValues(Config::Config());
    QCOMPARE(values.value(QStringLiteral("overview")).toMap(),
        (QVariantMap {{QStringLiteral("enabled"), true}, {QStringLiteral("zoom"), 0.5}, {QStringLiteral("card-gap"), 48.0},
            {QStringLiteral("card-radius"), 12.0}, {QStringLiteral("backdrop-dim"), 0.4}, {QStringLiteral("offscreen-indicators"), true}}));
    QCOMPARE(values.value(QStringLiteral("minimap")).toMap(),
        (QVariantMap {{QStringLiteral("enabled"), true}, {QStringLiteral("delay-ms"), 200}, {QStringLiteral("size"), 0.2},
            {QStringLiteral("windows"), QStringLiteral("live")}, {QStringLiteral("shortcut-hint"), true}}));
    QCOMPARE(values.value(QStringLiteral("zoom")).toMap(),
        (QVariantMap {{QStringLiteral("magnifier"), true}, {QStringLiteral("touchpad-speed"), 0.004}}));
    QVERIFY(values.contains(QStringLiteral("animations/overview-zoom")));
    QCOMPARE(values.value(QStringLiteral("gestures/touchpad")).toMap().value(QStringLiteral("pinch")).toString(), QStringLiteral("zoom"));
    QCOMPARE(
        values.value(QStringLiteral("gestures/touchscreen")).toMap().value(QStringLiteral("pinch")).toString(), QStringLiteral("zoom"));
}

void TestSettingsOverviewValues::customized()
{
    const auto loaded = Config::loadString(QStringLiteral(R"(
overview { off; zoom 0.3; card-gap 20; card-radius 4; backdrop-dim 0.75; offscreen-indicators false; }
minimap { off; delay-ms 120; size 0.35; windows "outlines"; shortcut-hint false; }
zoom { magnifier false; touchpad-speed 0.012; }
animations { overview-zoom { spring damping-ratio=0.9 stiffness=600 epsilon=0.0001; }; }
)"),
        QStringLiteral("config.kdl"));
    QVERIFY2(loaded, loaded ? "" : qPrintable(loaded.error().toString()));
    const QVariantMap values = globalValues(loaded->config);
    QCOMPARE(values.value(QStringLiteral("overview")).toMap(),
        (QVariantMap {{QStringLiteral("enabled"), false}, {QStringLiteral("zoom"), 0.3}, {QStringLiteral("card-gap"), 20.0},
            {QStringLiteral("card-radius"), 4.0}, {QStringLiteral("backdrop-dim"), 0.75},
            {QStringLiteral("offscreen-indicators"), false}}));
    QCOMPARE(values.value(QStringLiteral("minimap")).toMap(),
        (QVariantMap {{QStringLiteral("enabled"), false}, {QStringLiteral("delay-ms"), 120}, {QStringLiteral("size"), 0.35},
            {QStringLiteral("windows"), QStringLiteral("outlines")}, {QStringLiteral("shortcut-hint"), false}}));
    QCOMPARE(values.value(QStringLiteral("zoom")).toMap(),
        (QVariantMap {{QStringLiteral("magnifier"), false}, {QStringLiteral("touchpad-speed"), 0.012}}));
    const QVariantMap zoom = values.value(QStringLiteral("animations/overview-zoom")).toMap();
    QCOMPARE(zoom.value(QStringLiteral("kind")).toString(), QStringLiteral("spring"));
    QCOMPARE(zoom.value(QStringLiteral("damping-ratio")).toDouble(), 0.9);
    QCOMPARE(zoom.value(QStringLiteral("stiffness")).toDouble(), 600.0);
}

void TestSettingsOverviewValues::pinchZoom()
{
    const auto loaded = Config::loadString(
        QStringLiteral("gestures { touchpad { pinch \"off\"; }; touchscreen { pinch \"zoom\"; }; }\n"), QStringLiteral("config.kdl"));
    QVERIFY2(loaded, loaded ? "" : qPrintable(loaded.error().toString()));
    const QVariantMap values = globalValues(loaded->config);
    QCOMPARE(values.value(QStringLiteral("gestures/touchpad")).toMap().value(QStringLiteral("pinch")).toString(), QStringLiteral("off"));
    QCOMPARE(
        values.value(QStringLiteral("gestures/touchscreen")).toMap().value(QStringLiteral("pinch")).toString(), QStringLiteral("zoom"));
}

QTEST_MAIN(TestSettingsOverviewValues)
#include "test_settings_overview_values.moc"
