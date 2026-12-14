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
    void minimapWorkspaceChoices();
};

void TestSettingsOverviewValues::defaults()
{
    const QVariantMap values = globalValues(Config::Config());
    QCOMPARE(values.value(QStringLiteral("overview")).toMap(),
        (QVariantMap {
            {QStringLiteral("enabled"), true}, {QStringLiteral("backdrop-dim"), 0.2}, {QStringLiteral("offscreen-indicators"), true}}));
    QCOMPARE(values.value(QStringLiteral("minimap")).toMap(),
        (QVariantMap {{QStringLiteral("enabled"), true}, {QStringLiteral("delay-ms"), 200}, {QStringLiteral("size"), 0.2},
            {QStringLiteral("max-width"), 0.3}, {QStringLiteral("workspaces"), QStringLiteral("current")},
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
overview { off; backdrop-dim 0.75; offscreen-indicators false; }
minimap { off; delay-ms 120; size 0.35; max-width 0.5; workspaces "adjacent"; windows "outlines"; shortcut-hint false; }
zoom { magnifier false; touchpad-speed 0.012; }
animations { overview-zoom { spring damping-ratio=0.9 stiffness=600 epsilon=0.0001; }; }
)"),
        QStringLiteral("config.kdl"));
    QVERIFY2(loaded, loaded ? "" : qPrintable(loaded.error().toString()));
    const QVariantMap values = globalValues(loaded->config);
    QCOMPARE(values.value(QStringLiteral("overview")).toMap(),
        (QVariantMap {
            {QStringLiteral("enabled"), false}, {QStringLiteral("backdrop-dim"), 0.75}, {QStringLiteral("offscreen-indicators"), false}}));
    QCOMPARE(values.value(QStringLiteral("minimap")).toMap(),
        (QVariantMap {{QStringLiteral("enabled"), false}, {QStringLiteral("delay-ms"), 120}, {QStringLiteral("size"), 0.35},
            {QStringLiteral("max-width"), 0.5}, {QStringLiteral("workspaces"), QStringLiteral("adjacent")},
            {QStringLiteral("windows"), QStringLiteral("outlines")}, {QStringLiteral("shortcut-hint"), false}}));
    QCOMPARE(values.value(QStringLiteral("zoom")).toMap(),
        (QVariantMap {{QStringLiteral("magnifier"), false}, {QStringLiteral("touchpad-speed"), 0.012}}));
    const QVariantMap zoom = values.value(QStringLiteral("animations/overview-zoom")).toMap();
    QCOMPARE(zoom.value(QStringLiteral("kind")).toString(), QStringLiteral("spring"));
    QCOMPARE(zoom.value(QStringLiteral("damping-ratio")).toDouble(), 0.9);
    QCOMPARE(zoom.value(QStringLiteral("stiffness")).toDouble(), 600.0);
}

void TestSettingsOverviewValues::minimapWorkspaceChoices()
{
    for (const QString &choice : {QStringLiteral("current"), QStringLiteral("adjacent"), QStringLiteral("all")}) {
        const auto loaded
            = Config::loadString(QStringLiteral("minimap { workspaces \"%1\"; }\n").arg(choice), QStringLiteral("config.kdl"));
        QVERIFY2(loaded, loaded ? "" : qPrintable(loaded.error().toString()));
        QCOMPARE(
            globalValues(loaded->config).value(QStringLiteral("minimap")).toMap().value(QStringLiteral("workspaces")).toString(), choice);
    }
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
