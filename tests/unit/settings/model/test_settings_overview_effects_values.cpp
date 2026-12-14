#include "config/loader.h"
#include "values/configvalues.h"

#include <QTest>

using namespace Konveyor;
using namespace Konveyor::Settings;

class TestSettingsOverviewEffectsValues : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void defaults();
    void overridesShowOverThePreset();
    void everyPresetIsListed();
    void hoverSpring();
    void cascadeOriginFollowsTheSelection();
};

namespace
{

QVariantMap block(const QVariantMap &look, const QString &name)
{
    return look.value(name).toMap();
}

QVariantMap loaded(const QString &text)
{
    const auto config = Config::loadString(text, QStringLiteral("config.kdl"));
    if (!config) {
        qWarning("%s", qPrintable(config.error().toString()));
        return {};
    }
    return globalValues(config->config);
}

}

void TestSettingsOverviewEffectsValues::defaults()
{
    const QVariantMap look = globalValues(Config::Config()).value(QStringLiteral("overview-effects")).toMap();
    QCOMPARE(look.value(QStringLiteral("preset")).toString(), QStringLiteral("default"));
    QCOMPARE(block(look, QStringLiteral("backdrop")),
        (QVariantMap {{QStringLiteral("enabled"), true}, {QStringLiteral("blur"), 0.35}, {QStringLiteral("desaturate"), 0.15},
            {QStringLiteral("tint"),
                QVariantMap {{QStringLiteral("source"), QStringLiteral("color")}, {QStringLiteral("color"), QStringLiteral("#ff000000")}}},
            {QStringLiteral("tint-strength"), 0.0}, {QStringLiteral("parallax"), 0.03}}));
    QCOMPARE(block(look, QStringLiteral("vignette")),
        (QVariantMap {{QStringLiteral("enabled"), true}, {QStringLiteral("strength"), 0.3}, {QStringLiteral("radius"), 0.55},
            {QStringLiteral("softness"), 0.75}, {QStringLiteral("shape"), QStringLiteral("ellipse")},
            {QStringLiteral("color"),
                QVariantMap {{QStringLiteral("source"), QStringLiteral("color")}, {QStringLiteral("color"), QStringLiteral("#ff000000")}}},
            {QStringLiteral("over-windows"), false}}));
    QCOMPARE(block(look, QStringLiteral("hover")).value(QStringLiteral("glow-color")).toMap().value(QStringLiteral("source")).toString(),
        QStringLiteral("accent"));
    QCOMPARE(block(look, QStringLiteral("selection")),
        (QVariantMap {{QStringLiteral("glide"), true}, {QStringLiteral("style"), QStringLiteral("ring")}}));
    QCOMPARE(block(look, QStringLiteral("separators")), (QVariantMap {{QStringLiteral("reveal"), true}}));
    QCOMPARE(block(look, QStringLiteral("ambient")).value(QStringLiteral("enabled")).toBool(), false);
    QCOMPARE(block(look, QStringLiteral("ambient")).value(QStringLiteral("style")).toString(), QStringLiteral("stars"));
    QCOMPARE(block(look, QStringLiteral("cascade")).value(QStringLiteral("origin")).toString(), QStringLiteral("pointer"));
}

void TestSettingsOverviewEffectsValues::overridesShowOverThePreset()
{
    const QVariantMap look = loaded(QStringLiteral(R"(
overview-effects {
    preset "subtle"
    vignette { strength 0.45; shape "edges"; color "accent"; }
    depth { on; reach 2; }
    edge-glow { off; }
    ambient { style "motes"; }
}
)"))
                                 .value(QStringLiteral("overview-effects"))
                                 .toMap();
    QCOMPARE(look.value(QStringLiteral("preset")).toString(), QStringLiteral("subtle"));
    const QVariantMap vignette = block(look, QStringLiteral("vignette"));
    QCOMPARE(vignette.value(QStringLiteral("strength")).toDouble(), 0.45);
    QCOMPARE(vignette.value(QStringLiteral("radius")).toDouble(), 0.6);
    QCOMPARE(vignette.value(QStringLiteral("shape")).toString(), QStringLiteral("edges"));
    QCOMPARE(vignette.value(QStringLiteral("color")).toMap().value(QStringLiteral("source")).toString(), QStringLiteral("accent"));
    QCOMPARE(block(look, QStringLiteral("depth")).value(QStringLiteral("enabled")).toBool(), true);
    QCOMPARE(block(look, QStringLiteral("depth")).value(QStringLiteral("reach")).toDouble(), 2.0);
    QCOMPARE(block(look, QStringLiteral("edge-glow")).value(QStringLiteral("enabled")).toBool(), false);
    QCOMPARE(block(look, QStringLiteral("ambient")).value(QStringLiteral("enabled")).toBool(), true);
    QCOMPARE(block(look, QStringLiteral("ambient")).value(QStringLiteral("style")).toString(), QStringLiteral("motes"));
    const QVariantMap subtle = look.value(QStringLiteral("presets")).toMap().value(QStringLiteral("subtle")).toMap();
    QCOMPARE(block(subtle, QStringLiteral("vignette")).value(QStringLiteral("strength")).toDouble(), 0.2);
    QCOMPARE(block(subtle, QStringLiteral("depth")).value(QStringLiteral("enabled")).toBool(), false);
}

void TestSettingsOverviewEffectsValues::everyPresetIsListed()
{
    const QVariantMap presets
        = globalValues(Config::Config()).value(QStringLiteral("overview-effects")).toMap().value(QStringLiteral("presets")).toMap();
    QCOMPARE(presets.keys(),
        (QStringList {QStringLiteral("default"), QStringLiteral("none"), QStringLiteral("showy"), QStringLiteral("subtle")}));
    for (auto it = presets.cbegin(); it != presets.cend(); ++it) {
        QCOMPARE(it.value().toMap().value(QStringLiteral("preset")).toString(), it.key());
    }
    const QVariantMap none = presets.value(QStringLiteral("none")).toMap();
    for (const QString &name : {QStringLiteral("backdrop"), QStringLiteral("vignette"), QStringLiteral("shadows"), QStringLiteral("depth"),
             QStringLiteral("hover"), QStringLiteral("edge-glow"), QStringLiteral("ambient"), QStringLiteral("cascade")}) {
        QVERIFY2(!block(none, name).value(QStringLiteral("enabled")).toBool(), qPrintable(name));
    }
    QCOMPARE(block(none, QStringLiteral("selection")).value(QStringLiteral("glide")).toBool(), false);
    QCOMPARE(block(none, QStringLiteral("separators")).value(QStringLiteral("reveal")).toBool(), false);
    const QVariantMap showy = presets.value(QStringLiteral("showy")).toMap();
    QCOMPARE(block(showy, QStringLiteral("ambient")).value(QStringLiteral("enabled")).toBool(), true);
    QCOMPARE(block(showy, QStringLiteral("backdrop")).value(QStringLiteral("tint")).toMap().value(QStringLiteral("source")).toString(),
        QStringLiteral("accent"));
    QCOMPARE(presets.value(QStringLiteral("default")).toMap().value(QStringLiteral("backdrop")),
        globalValues(Config::Config()).value(QStringLiteral("overview-effects")).toMap().value(QStringLiteral("backdrop")));
}

void TestSettingsOverviewEffectsValues::hoverSpring()
{
    const QVariantMap defaults = globalValues(Config::defaultConfig()).value(QStringLiteral("animations/overview-hover")).toMap();
    QCOMPARE(defaults.value(QStringLiteral("kind")).toString(), QStringLiteral("spring"));
    QCOMPARE(defaults.value(QStringLiteral("damping-ratio")).toDouble(), 0.8);
    QCOMPARE(defaults.value(QStringLiteral("stiffness")).toDouble(), 900.0);
    const QVariantMap tuned
        = loaded(QStringLiteral("animations { overview-hover { spring damping-ratio=0.6 stiffness=500 epsilon=0.0001; }; }\n"))
              .value(QStringLiteral("animations/overview-hover"))
              .toMap();
    QCOMPARE(tuned.value(QStringLiteral("damping-ratio")).toDouble(), 0.6);
    QCOMPARE(tuned.value(QStringLiteral("stiffness")).toDouble(), 500.0);
}

void TestSettingsOverviewEffectsValues::cascadeOriginFollowsTheSelection()
{
    const QVariantMap look = loaded(QStringLiteral("overview-effects {\n    cascade { origin \"selection\"; }\n}\n"))
                                 .value(QStringLiteral("overview-effects"))
                                 .toMap();
    QCOMPARE(block(look, QStringLiteral("cascade")).value(QStringLiteral("origin")).toString(), QStringLiteral("selection"));
}

QTEST_MAIN(TestSettingsOverviewEffectsValues)
#include "test_settings_overview_effects_values.moc"
