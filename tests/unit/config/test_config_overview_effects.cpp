#include "configtesthelpers.h"

#include <QTest>

using namespace Konveyor::Config;
using namespace Konveyor::Config::Testing;

namespace
{

QString effects(const QString &body)
{
    return QStringLiteral("overview-effects {\n%1\n}\n").arg(body);
}

OverviewEffects load(const QString &body)
{
    return parsed(effects(body)).overviewEffects;
}

}

class TestConfigOverviewEffects : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void structDefaultsEqualTheDefaultPreset();
    void noSectionMeansTheDefaultPreset();
    void everyPresetDecodes_data();
    void everyPresetDecodes();
    void nonePresetTurnsEveryEffectOff();
    void subtleAndShowyValues();
    void overridesApplyPerKey();
    void overrideBeforeThePresetStillWins();
    void aBlockTurnsItsEffectOnUnlessOff();
    void colorsDecode();
    void keywordsDecode();
    void everyNumberDecodes();
    void ranges_data();
    void ranges();
    void unknownNamesFailWithTheNode();
    void selectionStyleMustNameABorderStyle();
    void hoverSpringDefaultsAndOverrides();
    void shippedConfigIsTheDefaultPreset();
};

void TestConfigOverviewEffects::structDefaultsEqualTheDefaultPreset()
{
    QCOMPARE(OverviewEffects {}, overviewEffectsPreset(OverviewEffectsPreset::Default));
    QCOMPARE(OverviewEffects {}.preset, OverviewEffectsPreset::Default);
}

void TestConfigOverviewEffects::noSectionMeansTheDefaultPreset()
{
    QCOMPARE(parsed(QString()).overviewEffects, OverviewEffects {});
}

void TestConfigOverviewEffects::everyPresetDecodes_data()
{
    QTest::addColumn<QString>("name");
    QTest::addColumn<OverviewEffectsPreset>("preset");
    QTest::newRow("none") << "none" << OverviewEffectsPreset::None;
    QTest::newRow("subtle") << "subtle" << OverviewEffectsPreset::Subtle;
    QTest::newRow("default") << "default" << OverviewEffectsPreset::Default;
    QTest::newRow("showy") << "showy" << OverviewEffectsPreset::Showy;
}

void TestConfigOverviewEffects::everyPresetDecodes()
{
    QFETCH(QString, name);
    QFETCH(OverviewEffectsPreset, preset);
    const OverviewEffects loaded = load(QStringLiteral("preset \"%1\"").arg(name));
    QCOMPARE(loaded, overviewEffectsPreset(preset));
    QCOMPARE(loaded.preset, preset);
}

void TestConfigOverviewEffects::nonePresetTurnsEveryEffectOff()
{
    const OverviewEffects none = overviewEffectsPreset(OverviewEffectsPreset::None);
    QVERIFY(!none.backdrop.enabled);
    QVERIFY(!none.vignette.enabled);
    QVERIFY(!none.shadows.enabled);
    QVERIFY(!none.depth.enabled);
    QVERIFY(!none.hover.enabled);
    QVERIFY(!none.selection.glide);
    QVERIFY(!none.edgeGlow.enabled);
    QVERIFY(!none.separators.reveal);
    QVERIFY(!none.ambient.enabled);
    QVERIFY(!none.cascade.enabled);
}

void TestConfigOverviewEffects::subtleAndShowyValues()
{
    const OverviewEffects subtle = overviewEffectsPreset(OverviewEffectsPreset::Subtle);
    QCOMPARE(subtle.backdrop.blur, 0.2);
    QCOMPARE(subtle.backdrop.parallax, 0.0);
    QCOMPARE(subtle.vignette.strength, 0.2);
    QCOMPARE(subtle.shadows.radius, 24.0);
    QVERIFY(!subtle.depth.enabled);
    QCOMPARE(subtle.hover.glow, 0.0);
    QVERIFY(!subtle.edgeGlow.enabled);
    QVERIFY(!subtle.ambient.enabled);
    const OverviewEffects showy = overviewEffectsPreset(OverviewEffectsPreset::Showy);
    QCOMPARE(showy.backdrop.tint.source, ColorSource::SystemAccent);
    QCOMPARE(showy.backdrop.tintStrength, 0.12);
    QVERIFY(showy.vignette.overWindows);
    QVERIFY(showy.hover.pulse);
    QCOMPARE(showy.edgeGlow.size, 96.0);
    QVERIFY(showy.ambient.enabled);
    QCOMPARE(showy.ambient.style, AmbientStyle::Stars);
}

void TestConfigOverviewEffects::overridesApplyPerKey()
{
    const OverviewEffects loaded = load(QStringLiteral("preset \"showy\"\nvignette { strength 0.1; }\nshadows { radius 12; }"));
    OverviewEffects expected = overviewEffectsPreset(OverviewEffectsPreset::Showy);
    expected.vignette.strength = 0.1;
    expected.shadows.radius = 12;
    QCOMPARE(loaded, expected);
    QCOMPARE(loaded.vignette.radius, 0.45);
    QCOMPARE(loaded.shadows.strength, 0.55);
}

void TestConfigOverviewEffects::overrideBeforeThePresetStillWins()
{
    const OverviewEffects loaded = load(QStringLiteral("vignette { strength 0.1; }\npreset \"subtle\""));
    OverviewEffects expected = overviewEffectsPreset(OverviewEffectsPreset::Subtle);
    expected.vignette.strength = 0.1;
    QCOMPARE(loaded, expected);
}

void TestConfigOverviewEffects::aBlockTurnsItsEffectOnUnlessOff()
{
    QVERIFY(load(QStringLiteral("preset \"none\"\nvignette { strength 0.4; }")).vignette.enabled);
    QVERIFY(load(QStringLiteral("preset \"none\"\nambient { on; }")).ambient.enabled);
    QVERIFY(load(QStringLiteral("ambient { density 0.8; }")).ambient.enabled);
    QVERIFY(!load(QStringLiteral("shadows { off; radius 40; }")).shadows.enabled);
    QCOMPARE(load(QStringLiteral("shadows { off; radius 40; }")).shadows.radius, 40.0);
    QVERIFY(!load(QStringLiteral("preset \"showy\"\nambient { off; }")).ambient.enabled);
    QVERIFY(mustFail(effects(QStringLiteral("vignette { on; off; }"))).message.contains(QStringLiteral("cannot use both")));
    QVERIFY(!load(QStringLiteral("selection { glide false; }")).selection.glide);
    QVERIFY(!load(QStringLiteral("separators { reveal false; }")).separators.reveal);
}

void TestConfigOverviewEffects::colorsDecode()
{
    const OverviewEffects loaded = load(QStringLiteral("backdrop { tint \"accent\"; }\n"
                                                       "vignette { color \"#102030\"; }\n"
                                                       "hover { glow-color \"#ff0000\"; }\n"
                                                       "edge-glow { color \"#00ff00\"; }\n"
                                                       "ambient { color \"#0000ff\"; }"));
    QCOMPARE(loaded.backdrop.tint.source, ColorSource::SystemAccent);
    QCOMPARE(loaded.vignette.color.color, QColor(0x10, 0x20, 0x30));
    QCOMPARE(loaded.hover.glowColor.color, QColor(255, 0, 0));
    QCOMPARE(loaded.edgeGlow.color.color, QColor(0, 255, 0));
    QCOMPARE(loaded.ambient.color.color, QColor(0, 0, 255));
    QCOMPARE(OverviewEffects {}.hover.glowColor.source, ColorSource::SystemAccent);
    QCOMPARE(OverviewEffects {}.vignette.color.color, QColor(0, 0, 0));
}

void TestConfigOverviewEffects::keywordsDecode()
{
    const OverviewEffects loaded = load(QStringLiteral("vignette { shape \"edges\"; over-windows true; }\n"
                                                       "ambient { style \"motes\"; }\n"
                                                       "cascade { origin \"selection\"; spread 0.4; }\n"
                                                       "hover { pulse true; }"));
    QCOMPARE(loaded.vignette.shape, VignetteShape::Edges);
    QVERIFY(loaded.vignette.overWindows);
    QCOMPARE(loaded.ambient.style, AmbientStyle::Motes);
    QCOMPARE(loaded.cascade.origin, CascadeOrigin::Selection);
    QCOMPARE(loaded.cascade.spread, 0.4);
    QVERIFY(loaded.cascade.enabled);
    QVERIFY(loaded.hover.pulse);
}

void TestConfigOverviewEffects::everyNumberDecodes()
{
    const OverviewEffects loaded = parsed(QStringLiteral("overview-effects {\n"
                                                         "  backdrop { blur 0.5; desaturate 0.4; tint-strength 0.2; parallax 0.05; }\n"
                                                         "  vignette { strength 0.6; radius 0.7; softness 0.9; }\n"
                                                         "  shadows { strength 0.3; radius 40; offset -12; }\n"
                                                         "  depth { fade 0.45; desaturate 0.35; reach 2; }\n"
                                                         "  hover { lift 0.05; glow 0.8; glow-radius 30; }\n"
                                                         "  ambient { density 0.7; speed 1.5; size 3; twinkle 0.25; opacity 0.9; }\n"
                                                         "}\n"))
                                       .overviewEffects;
    QCOMPARE(loaded.backdrop.blur, 0.5);
    QCOMPARE(loaded.backdrop.desaturate, 0.4);
    QCOMPARE(loaded.backdrop.tintStrength, 0.2);
    QCOMPARE(loaded.backdrop.parallax, 0.05);
    QCOMPARE(loaded.vignette.strength, 0.6);
    QCOMPARE(loaded.vignette.radius, 0.7);
    QCOMPARE(loaded.vignette.softness, 0.9);
    QCOMPARE(loaded.shadows.strength, 0.3);
    QCOMPARE(loaded.shadows.radius, 40.0);
    QCOMPARE(loaded.shadows.offset, -12.0);
    QCOMPARE(loaded.depth.fade, 0.45);
    QCOMPARE(loaded.depth.desaturate, 0.35);
    QCOMPARE(loaded.depth.reach, 2.0);
    QCOMPARE(loaded.hover.lift, 0.05);
    QCOMPARE(loaded.hover.glow, 0.8);
    QCOMPARE(loaded.hover.glowRadius, 30.0);
    QCOMPARE(loaded.ambient.density, 0.7);
    QCOMPARE(loaded.ambient.speed, 1.5);
    QCOMPARE(loaded.ambient.size, 3.0);
    QCOMPARE(loaded.ambient.twinkle, 0.25);
    QCOMPARE(loaded.ambient.opacity, 0.9);
}

void TestConfigOverviewEffects::ranges_data()
{
    QTest::addColumn<QString>("block");
    QTest::addColumn<QString>("key");
    QTest::addColumn<QString>("value");
    QTest::addColumn<bool>("valid");
    const auto row = [](const char *block, const char *key, const char *low, const char *high, const char *below, const char *above) {
        QTest::newRow(qPrintable(QStringLiteral("%1 %2 low").arg(QLatin1String(block), QLatin1String(key)))) << block << key << low << true;
        QTest::newRow(qPrintable(QStringLiteral("%1 %2 high").arg(QLatin1String(block), QLatin1String(key))))
            << block << key << high << true;
        QTest::newRow(qPrintable(QStringLiteral("%1 %2 below").arg(QLatin1String(block), QLatin1String(key))))
            << block << key << below << false;
        QTest::newRow(qPrintable(QStringLiteral("%1 %2 above").arg(QLatin1String(block), QLatin1String(key))))
            << block << key << above << false;
    };
    row("backdrop", "blur", "0", "1", "-0.1", "1.1");
    row("backdrop", "desaturate", "0", "1", "-0.1", "1.1");
    row("backdrop", "tint-strength", "0", "1", "-0.1", "1.1");
    row("backdrop", "parallax", "0", "0.1", "-0.01", "0.11");
    row("vignette", "strength", "0", "1", "-0.1", "1.1");
    row("vignette", "radius", "0", "1.5", "-0.1", "1.6");
    row("vignette", "softness", "0.05", "1.5", "0.04", "1.6");
    row("shadows", "strength", "0", "1", "-0.1", "1.1");
    row("shadows", "radius", "0", "128", "-1", "129");
    row("shadows", "offset", "-64", "64", "-65", "65");
    row("depth", "fade", "0", "1", "-0.1", "1.1");
    row("depth", "desaturate", "0", "1", "-0.1", "1.1");
    row("depth", "reach", "0", "4", "-0.1", "4.1");
    row("hover", "lift", "0", "0.1", "-0.01", "0.11");
    row("hover", "glow", "0", "1", "-0.1", "1.1");
    row("hover", "glow-radius", "0", "96", "-1", "97");
    row("edge-glow", "strength", "0", "1", "-0.1", "1.1");
    row("edge-glow", "size", "8", "256", "7", "257");
    row("ambient", "density", "0", "1", "-0.1", "1.1");
    row("ambient", "speed", "0", "2", "-0.1", "2.1");
    row("ambient", "size", "0.5", "6", "0.4", "6.1");
    row("ambient", "twinkle", "0", "1", "-0.1", "1.1");
    row("ambient", "opacity", "0", "1", "-0.1", "1.1");
    row("cascade", "spread", "0", "0.6", "-0.1", "0.7");
}

void TestConfigOverviewEffects::ranges()
{
    QFETCH(QString, block);
    QFETCH(QString, key);
    QFETCH(QString, value);
    QFETCH(bool, valid);
    const QString text = effects(QStringLiteral("%1 { %2 %3; }").arg(block, key, value));
    if (valid) {
        QVERIFY2(loadString(text, QStringLiteral("config.kdl")).has_value(), qPrintable(text));
        return;
    }
    const LoadError error = mustFail(text);
    QVERIFY2(error.message.contains(key), qPrintable(error.message));
    QVERIFY2(error.message.contains(QStringLiteral("must be between")), qPrintable(error.message));
    QCOMPARE(error.location.line, 2);
}

void TestConfigOverviewEffects::unknownNamesFailWithTheNode()
{
    QVERIFY(mustFail(effects(QStringLiteral("preset \"loud\""))).message.contains(QStringLiteral("expected one of")));
    QVERIFY(mustFail(effects(QStringLiteral("glitter { on; }"))).message.contains(QStringLiteral("glitter")));
    QVERIFY(mustFail(effects(QStringLiteral("vignette { sparkle 1; }"))).message.contains(QStringLiteral("sparkle")));
    QVERIFY(mustFail(effects(QStringLiteral("vignette { shape \"round\"; }"))).message.contains(QStringLiteral("expected one of")));
    QVERIFY(mustFail(effects(QStringLiteral("ambient { style \"rain\"; }"))).message.contains(QStringLiteral("expected one of")));
    QVERIFY(mustFail(effects(QStringLiteral("cascade { origin \"corner\"; }"))).message.contains(QStringLiteral("expected one of")));
    QVERIFY(mustFail(effects(QStringLiteral("preset \"none\"\npreset \"showy\""))).message.contains(QStringLiteral("duplicate")));
    QVERIFY(mustFail(effects(QStringLiteral("vignette { color \"nonsense\"; }"))).message.contains(QStringLiteral("nonsense")));
    QVERIFY(mustFail(QStringLiteral("overview-effects 1\n")).message.length() > 0);
    QVERIFY(mustFail(effects(QString()) + effects(QString())).message.contains(QStringLiteral("duplicate")));
}

void TestConfigOverviewEffects::selectionStyleMustNameABorderStyle()
{
    QCOMPARE(load(QStringLiteral("selection { style \"ring\"; }")).selection.style, QStringLiteral("ring"));
    QCOMPARE(load(QStringLiteral("selection { style \"focus-ring\"; }")).selection.style, QStringLiteral("focus-ring"));
    const QString undefined = effects(QStringLiteral("selection { style \"Sparkles\"; }"));
    const LoadError error = mustFail(undefined);
    QVERIFY2(error.message.contains(QStringLiteral("Sparkles")), qPrintable(error.message));
    QVERIFY(error.message.contains(QStringLiteral("border-style")));
    QCOMPARE(error.location.line, 2);
    const QString defined
        = QStringLiteral("border-style \"Sparkles\" {\n layer \"elastic\" { colors \"accent\"; width 4; }\n}\n") + undefined;
    const auto loaded = loadString(defined, QStringLiteral("config.kdl"));
    QVERIFY2(loaded.has_value(), loaded ? "" : qPrintable(loaded.error().toString()));
    QCOMPARE(loaded->config.overviewEffects.selection.style, QStringLiteral("Sparkles"));
}

void TestConfigOverviewEffects::hoverSpringDefaultsAndOverrides()
{
    const AnimationParams defaults = parsed(QString()).animations.overviewHover;
    QVERIFY(defaults.enabled);
    const auto &spring = std::get<SpringParams>(defaults.kind);
    QCOMPARE(spring.dampingRatio, 0.8);
    QCOMPARE(spring.stiffness, 900.0);
    QCOMPARE(spring.epsilon, 0.0001);
    const Config config
        = parsed(QStringLiteral("animations {\n overview-hover { spring damping-ratio=0.6 stiffness=1200 epsilon=0.001; }\n}\n"));
    const auto &custom = std::get<SpringParams>(config.animations.overviewHover.kind);
    QCOMPARE(custom.dampingRatio, 0.6);
    QCOMPARE(custom.stiffness, 1200.0);
    QCOMPARE(config.animations.overviewZoom, parsed(QString()).animations.overviewZoom);
    QVERIFY(!parsed(QStringLiteral("animations {\n overview-hover { off; }\n}\n")).animations.overviewHover.enabled);
}

void TestConfigOverviewEffects::shippedConfigIsTheDefaultPreset()
{
    QFile file(QStringLiteral(KONVEYOR_SOURCE_DIR "/data/default-config.kdl"));
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto loaded = loadString(QString::fromUtf8(file.readAll()), QStringLiteral("default-config.kdl"));
    QVERIFY2(loaded.has_value(), qPrintable(loaded ? QString() : loaded.error().toString()));
    QCOMPARE(loaded->config.overviewEffects, overviewEffectsPreset(OverviewEffectsPreset::Default));
    QCOMPARE(loaded->config.animations.overviewHover, parsed(QString()).animations.overviewHover);
}

QTEST_MAIN(TestConfigOverviewEffects)
#include "test_config_overview_effects.moc"
