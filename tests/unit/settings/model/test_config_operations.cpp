#include "config/loader.h"
#include "document/configoperations.h"

#include <KConfigGroup>
#include <KSharedConfig>

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

class TestConfigOperations : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void appliesEveryOperationKind()
    {
        QFile file(QStringLiteral(KONVEYOR_SOURCE_DIR "/data/default-config.kdl"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QString original = QString::fromUtf8(file.readAll());

        const QJsonObject style {
            {QStringLiteral("name"), QStringLiteral("border-style")},
            {QStringLiteral("args"), QJsonArray {QStringLiteral("Nix-Style")}},
            {QStringLiteral("props"), QJsonObject {}},
            {QStringLiteral("children"),
                QJsonArray {QJsonObject {
                    {QStringLiteral("name"), QStringLiteral("layer")},
                    {QStringLiteral("args"), QJsonArray {QStringLiteral("gradient")}},
                    {QStringLiteral("props"), QJsonObject {}},
                    {QStringLiteral("children"),
                        QJsonArray {QJsonObject {
                            {QStringLiteral("name"), QStringLiteral("angle")},
                            {QStringLiteral("args"), QJsonArray {90}},
                        }}},
                }}},
        };
        const QJsonObject rule {
            {QStringLiteral("name"), QStringLiteral("window-rule")},
            {QStringLiteral("args"), QJsonArray {}},
            {QStringLiteral("props"), QJsonObject {}},
            {QStringLiteral("children"),
                QJsonArray {
                    QJsonObject {
                        {QStringLiteral("name"), QStringLiteral("match")},
                        {QStringLiteral("args"), QJsonArray {}},
                        {QStringLiteral("props"), QJsonObject {{QStringLiteral("app-id"), QStringLiteral("firefox")}}},
                    },
                    QJsonObject {{QStringLiteral("name"), QStringLiteral("open-floating")}, {QStringLiteral("args"), QJsonArray {true}}},
                }},
        };

        const QJsonObject batch {
            {QStringLiteral("config"),
                QJsonArray {
                    QJsonObject {
                        {QStringLiteral("op"), QStringLiteral("setValue")},
                        {QStringLiteral("path"), QStringLiteral("layout/gaps")},
                        {QStringLiteral("args"), QJsonArray {8}},
                    },
                    QJsonObject {
                        {QStringLiteral("op"), QStringLiteral("setFlag")},
                        {QStringLiteral("path"), QStringLiteral("disable-minimize")},
                        {QStringLiteral("enabled"), true},
                    },
                    QJsonObject {
                        {QStringLiteral("op"), QStringLiteral("setToggle")},
                        {QStringLiteral("path"), QStringLiteral("animations")},
                        {QStringLiteral("enabled"), false},
                    },
                    QJsonObject {{QStringLiteral("op"), QStringLiteral("setNode")},
                        {QStringLiteral("path"), QStringLiteral("border-style \"Nix-Style\"#0")},
                        {QStringLiteral("node"), style}},
                    QJsonObject {{QStringLiteral("op"), QStringLiteral("setCollection")},
                        {QStringLiteral("parent"), QStringLiteral("")},
                        {QStringLiteral("name"), QStringLiteral("window-rule")},
                        {QStringLiteral("key"), QStringLiteral("index")},
                        {QStringLiteral("nodes"), QJsonArray {rule}}},
                    QJsonObject {{QStringLiteral("op"), QStringLiteral("remove")},
                        {QStringLiteral("path"), QStringLiteral("hide-desktop-widgets")}},
                }},
        };

        const auto edited = Konveyor::Settings::applyConfigOperations(original, batch);
        QVERIFY2(edited, qPrintable(edited ? QString() : edited.error()));
        QVERIFY(edited->contains(QStringLiteral("gaps 8")));
        QVERIFY(edited->contains(QStringLiteral("disable-minimize")));
        QVERIFY(edited->contains(QStringLiteral("border-style \"Nix-Style\"")));
        QVERIFY(edited->contains(QStringLiteral("layer \"gradient\" { angle 90; }")));
        QVERIFY(edited->contains(QStringLiteral("open-floating true")));
        QVERIFY(!edited->contains(QStringLiteral("hide-desktop-widgets\n")));
        const auto loaded = Konveyor::Config::loadString(*edited, QString());
        QVERIFY2(loaded, qPrintable(loaded ? QString() : loaded.error().toString()));
        QVERIFY(!loaded->config.animations.enabled);
    }

    void rejectsUnknownOperations()
    {
        const QJsonObject batch {{QStringLiteral("config"),
            QJsonArray {QJsonObject {{QStringLiteral("op"), QStringLiteral("explode")}}}}};
        const auto edited = Konveyor::Settings::applyConfigOperations(QStringLiteral("layout {\n}\n"), batch);
        QVERIFY(!edited);
        QVERIFY(edited.error().contains(QStringLiteral("unknown config operation")));
    }

    void rejectsTaskbarKeysThatAreUnknownOrOfTheWrongType()
    {
        const auto check = [](const QString &key, const QJsonValue &value) {
            return Konveyor::Settings::validateTaskbarOperations(QJsonObject {{QStringLiteral("taskbar"), QJsonObject {{key, value}}}});
        };
        QVERIFY(check(QStringLiteral("iconSize"), 48));
        QVERIFY(check(QStringLiteral("showApps"), false));
        QVERIFY(check(QStringLiteral("launchers"), QJsonArray {QStringLiteral("a")}));
        QVERIFY(check(QStringLiteral("noSuchKey"), 1).error().contains(QStringLiteral("unknown taskbar setting")));
        QVERIFY(check(QStringLiteral("iconSize"), 1.5).error().contains(QStringLiteral("integer")));
        QVERIFY(check(QStringLiteral("iconSize"), QStringLiteral("big")).error().contains(QStringLiteral("invalid value")));
        QVERIFY(check(QStringLiteral("showApps"), 1).error().contains(QStringLiteral("invalid value")));
        QVERIFY(check(QStringLiteral("launchers"), QJsonArray {1}).error().contains(QStringLiteral("list of strings")));
    }

    void setFlagNeedsAnExplicitEnabled()
    {
        const QJsonObject batch {{QStringLiteral("config"),
            QJsonArray {QJsonObject {{QStringLiteral("op"), QStringLiteral("setFlag")}, {QStringLiteral("path"), QStringLiteral("disable-minimize")}}}}};
        const auto edited = Konveyor::Settings::applyConfigOperations(QStringLiteral("disable-minimize\n"), batch);
        QVERIFY(!edited);
        QVERIFY(edited.error().contains(QStringLiteral("enabled")));
    }

    void anIntegralValueOnAFloatLeafStillLoads()
    {
        const QJsonObject batch {{QStringLiteral("config"),
            QJsonArray {QJsonObject {{QStringLiteral("op"), QStringLiteral("setValue")}, {QStringLiteral("path"), QStringLiteral("zoom/touchpad-speed")},
                {QStringLiteral("args"), QJsonArray {1}}}}}};
        const auto edited = Konveyor::Settings::applyConfigOperations(QStringLiteral("zoom {\n    magnifier true\n}\n"), batch);
        QVERIFY2(edited, qPrintable(edited ? QString() : edited.error()));
        QVERIFY(edited->contains(QStringLiteral("touchpad-speed 1")));
    }

    void writesOnlyTheRequestedTaskbarKeys()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        qputenv("XDG_CONFIG_HOME", dir.path().toUtf8());
        const QString path = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/konveyor/taskbarrc");

        auto config = KSharedConfig::openConfig(path, KConfig::SimpleConfig);
        KConfigGroup(config, QStringLiteral("General")).writeEntry(QStringLiteral("showTooltips"), false);
        config->syncNow();

        const QJsonObject batch {{QStringLiteral("taskbar"),
            QJsonObject {
                {QStringLiteral("showApps"), false},
                {QStringLiteral("iconSize"), 48},
                {QStringLiteral("launchers"), QJsonArray {QStringLiteral("org.kde.konsole")}},
            }}};
        const auto written = Konveyor::Settings::applyTaskbarOperations(batch);
        QVERIFY2(written, qPrintable(written ? QString() : written.error()));

        const KConfigGroup group(KSharedConfig::openConfig(path, KConfig::SimpleConfig), QStringLiteral("General"));
        QCOMPARE(group.readEntry(QStringLiteral("showApps"), true), false);
        QCOMPARE(group.readEntry(QStringLiteral("iconSize"), 32), 48);
        QCOMPARE(group.readEntry(QStringLiteral("launchers"), QStringList {}), QStringList {QStringLiteral("org.kde.konsole")});
        QCOMPARE(group.readEntry(QStringLiteral("showTooltips"), true), false);
    }
};

QTEST_MAIN(TestConfigOperations)

#include "test_config_operations.moc"
