#include "controldriver.h"

#include <QQuickItem>

using namespace Konveyor::Settings::Testing;

class TestSettingsOverviewEffectsQml : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() { QVERIFY(m_home.setUp()); }

    void controls_data();
    void controls() { runControl(m_home); }

    void demoDrawsEveryPreset();

private:
    SettingsHome m_home;
};

namespace
{

constexpr const char *defaultPreset = "overview-effects { preset \"default\"; }\n";

void addSlider(const char *name, const char *label, const char *shown, const char *path, const char *written)
{
    addControl(name, {"OverviewPage", label, "edited", shown, path, written, defaultPreset});
}

}

void TestSettingsOverviewEffectsQml::controls_data()
{
    addControlColumns();
    addControl("preset clears overrides",
        {"OverviewPage", "Effects preset", "chosen", R"(["showy"])", "overview-effects", R"({"children":["preset"]})",
            "overview-effects { preset \"default\"; vignette { strength 0.5; }; hover { off; }; cascade { on; }; }\n"});
    addControl("preset written",
        {"OverviewPage", "Effects preset", "chosen", R"(["subtle"])", "overview-effects/preset", R"({"args":["subtle"]})", defaultPreset});
    addSlider("blur", "Wallpaper blur", "[50]", "overview-effects/backdrop/blur", R"({"args":[0.5]})");
    addSlider("desaturate", "Wallpaper color", "[20]", "overview-effects/backdrop/desaturate", R"({"args":[0.2]})");
    addSlider("tint strength", "Wallpaper tint", "[12]", "overview-effects/backdrop/tint-strength", R"({"args":[0.12]})");
    addSlider("parallax", "Wallpaper drift", "[4.5]", "overview-effects/backdrop/parallax", R"({"args":[0.045]})");
    addControl("tint color",
        {"OverviewPage", "Tint color", "edited", R"(["#102030"])", "overview-effects/backdrop/tint", R"({"args":["#102030"]})",
            defaultPreset});
    addControl("tint follows the theme",
        {"OverviewPage", "Tint color", "chosen", R"(["theme"])", "overview-effects/backdrop/tint", R"({"args":["accent"]})",
            defaultPreset});
    addSlider("vignette strength", "Vignette strength", "[45]", "overview-effects/vignette/strength", R"({"args":[0.45]})");
    addSlider("vignette radius", "Clear middle", "[0.7]", "overview-effects/vignette/radius", R"({"args":[0.7]})");
    addSlider("vignette softness", "Vignette softness", "[0.9]", "overview-effects/vignette/softness", R"({"args":[0.9]})");
    addControl("vignette shape",
        {"OverviewPage", "Vignette shape", "chosen", R"(["edges"])", "overview-effects/vignette/shape", R"({"args":["edges"]})",
            defaultPreset});
    addControl("vignette color",
        {"OverviewPage", "Vignette color", "edited", R"(["#203040"])", "overview-effects/vignette/color", R"({"args":["#203040"]})",
            defaultPreset});
    addControl("vignette over windows",
        {"OverviewPage", "Darken over the windows", "switched", "[true]", "overview-effects/vignette/over-windows", R"({"args":[true]})",
            defaultPreset});
    addControl("vignette off",
        {"OverviewPage", "Darken the corners", "switched", "[false]", "overview-effects/vignette", R"({"children":["off"]})",
            defaultPreset});
    addControl("vignette on under none",
        {"OverviewPage", "Darken the corners", "switched", "[true]", "overview-effects/vignette", R"({"children":["on"]})",
            "overview-effects { preset \"none\"; }\n"});
    addControl("vignette back to the preset",
        {"OverviewPage", "Darken the corners", "switched", "[true]", "overview-effects/vignette", "null",
            "overview-effects { preset \"default\"; vignette { off; }; }\n"});
    addControl("vignette off keeps overrides",
        {"OverviewPage", "Darken the corners", "switched", "[false]", "overview-effects/vignette", R"({"children":["strength","off"]})",
            "overview-effects { preset \"default\"; vignette { strength 0.5; }; }\n"});
    addControl("key reset removes the empty block",
        {"OverviewPage", "Vignette strength", "reset", "[]", "overview-effects/vignette", "null",
            "overview-effects { preset \"default\"; vignette { strength 0.5; }; }\n"});
    addControl("key reset keeps the switch",
        {"OverviewPage", "Vignette strength", "reset", "[]", "overview-effects/vignette", R"({"children":["on"]})",
            "overview-effects { preset \"none\"; vignette { on; strength 0.5; }; }\n"});
    addSlider("shadow strength", "Shadow strength", "[55]", "overview-effects/shadows/strength", R"({"args":[0.55]})");
    addSlider("shadow radius", "Shadow size", "[40]", "overview-effects/shadows/radius", R"({"args":[40]})");
    addSlider("shadow offset", "Shadow drop", "[-6]", "overview-effects/shadows/offset", R"({"args":[-6]})");
    addSlider("depth fade", "Row darkening", "[35]", "overview-effects/depth/fade", R"({"args":[0.35]})");
    addSlider("depth desaturate", "Row greying", "[50]", "overview-effects/depth/desaturate", R"({"args":[0.5]})");
    addSlider("depth reach", "Rows kept bright", "[1.5]", "overview-effects/depth/reach", R"({"args":[1.5]})");
    addSlider("hover lift", "Lift", "[5]", "overview-effects/hover/lift", R"({"args":[0.05]})");
    addSlider("hover glow", "Glow", "[70]", "overview-effects/hover/glow", R"({"args":[0.7]})");
    addSlider("hover glow radius", "Glow size", "[36]", "overview-effects/hover/glow-radius", R"({"args":[36]})");
    addControl("hover glow color",
        {"OverviewPage", "Glow color", "edited", R"(["#3daee9"])", "overview-effects/hover/glow-color", R"({"args":["#3daee9"]})",
            defaultPreset});
    addControl("hover pulse",
        {"OverviewPage", "Breathe", "switched", "[true]", "overview-effects/hover/pulse", R"({"args":[true]})", defaultPreset});
    addControl("glide off",
        {"OverviewPage", "Glide the selection", "switched", "[false]", "overview-effects/selection/glide", R"({"args":[false]})",
            defaultPreset});
    addControl("glide back to the preset",
        {"OverviewPage", "Glide the selection", "switched", "[true]", "overview-effects/selection", "null",
            "overview-effects { preset \"default\"; selection { glide false; }; }\n"});
    addSlider("edge glow strength", "Edge glow strength", "[50]", "overview-effects/edge-glow/strength", R"({"args":[0.5]})");
    addSlider("edge glow size", "Edge glow size", "[96]", "overview-effects/edge-glow/size", R"({"args":[96]})");
    addControl("edge glow color",
        {"OverviewPage", "Edge glow color", "edited", R"(["#ffaa00"])", "overview-effects/edge-glow/color", R"({"args":["#ffaa00"]})",
            defaultPreset});
    addControl("reveal off",
        {"OverviewPage", "Reveal the workspace lines", "switched", "[false]", "overview-effects/separators/reveal", R"({"args":[false]})",
            defaultPreset});
    addControl("ambient on",
        {"OverviewPage", "Floating stars", "switched", "[true]", "overview-effects/ambient", R"({"children":["on"]})", defaultPreset});
    addControl("ambient style",
        {"OverviewPage", "Particles", "chosen", R"(["motes"])", "overview-effects/ambient/style", R"({"args":["motes"]})",
            "overview-effects { preset \"showy\"; }\n"});
    addSlider("ambient density", "How many", "[60]", "overview-effects/ambient/density", R"({"args":[0.6]})");
    addSlider("ambient speed", "Drift speed", "[1.2]", "overview-effects/ambient/speed", R"({"args":[1.2]})");
    addSlider("ambient size", "Particle size", "[2.5]", "overview-effects/ambient/size", R"({"args":[2.5]})");
    addSlider("ambient twinkle", "Twinkle", "[80]", "overview-effects/ambient/twinkle", R"({"args":[0.8]})");
    addSlider("ambient opacity", "Particle brightness", "[40]", "overview-effects/ambient/opacity", R"({"args":[0.4]})");
    addControl("ambient color",
        {"OverviewPage", "Particle color", "edited", R"(["#ccddff"])", "overview-effects/ambient/color", R"({"args":["#ccddff"]})",
            defaultPreset});
}

void TestSettingsOverviewEffectsQml::demoDrawsEveryPreset()
{
    m_home.resetConfig(std::nullopt);
    WarningLog log;
    QQmlEngine engine;
    QString error;
    const std::unique_ptr<QObject> window = m_home.create(engine, R"(
import QtQuick.Window
import "previews"
Window {
    width: 1200
    height: 640
    visible: true
    Column {
        Repeater {
            model: ["none", "subtle", "default", "showy"]
            Item {
                required property string modelData
                width: 1200
                height: 160
                OverviewDemo {
                    output: ({ width: 5120, height: 1440 })
                    effects: SettingsStore.values["overview-effects"].presets[parent.modelData]
                    dim: 0.2
                    active: true
                    indicators: true
                }
            }
        }
    }
}
)",
        &error);
    QVERIFY2(window, qPrintable(error));
    QVERIFY(QTest::qWaitForWindowExposed(qobject_cast<QQuickWindow *>(window.get())));
    QTest::qWait(50);
    QCOMPARE(log.take(), QStringList {});
}

QTEST_MAIN(TestSettingsOverviewEffectsQml)
#include "test_settings_overview_effects_qml.moc"
