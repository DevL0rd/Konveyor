#include "config/loader.h"
#include "document/configmigration.h"

#include <QFile>
#include <QTest>

#include <algorithm>

using namespace Konveyor::Settings;

namespace
{

const QString fileName = QStringLiteral("/tmp/konveyor-migration/config.kdl");

QString shippedDefaults()
{
    QFile file(QStringLiteral(KONVEYOR_SOURCE_DIR "/data/default-config.kdl"));
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

const ConfigMigration &migration(const QString &id)
{
    for (const ConfigMigration &candidate : configMigrations()) {
        if (candidate.id == id) {
            return candidate;
        }
    }
    qFatal("missing migration %s", qPrintable(id));
}

QString applied(const QString &id, const QString &text)
{
    const auto result = applyMigration(migration(id), text, fileName, shippedDefaults());
    return result ? *result : QStringLiteral("<error: ") + result.error() + QLatin1Char('>');
}

}

class TestSettingsMigrationOverview : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void pinchBecomesZoomOnBothDevices()
    {
        const QString text = QStringLiteral("// mine\ngestures {\n    touchpad {\n        pinch \"toggle-overview\" // old\n"
                                            "        pinch-fingers 3\n    }\n    touchscreen {\n        pinch \"off\"\n    }\n}\n");
        const QString result = applied(QStringLiteral("pinch-zoom"), text);
        const auto loaded = Konveyor::Config::loadString(result, fileName);
        QVERIFY2(loaded.has_value(), qPrintable(result));
        QCOMPARE(loaded->config.gestures.touchpad.pinch, Konveyor::Config::PinchAction::Zoom);
        QCOMPARE(loaded->config.gestures.touchpad.pinchFingers, 3);
        QCOMPARE(loaded->config.gestures.touchscreen.pinch, Konveyor::Config::PinchAction::Off);
        QVERIFY(result.contains(QStringLiteral("// mine")));
        QVERIFY(!result.contains(QStringLiteral("toggle-overview")));
    }

    void aConfigWithoutAnOldPinchIsReturnedAsIs()
    {
        const QString text = QStringLiteral("layout {\n    gaps 8\n}\n");
        QCOMPARE(applied(QStringLiteral("pinch-zoom"), text), text);
    }

    void theOverviewBindIsAddedToExistingBinds()
    {
        const QString text = QStringLiteral("binds {\n    Mod+T { spawn \"kitty\"; }\n}\n");
        const QString result = applied(QStringLiteral("overview-bind"), text);
        const auto loaded = Konveyor::Config::loadString(result, fileName);
        QVERIFY2(loaded.has_value(), qPrintable(result));
        QVERIFY(std::ranges::any_of(loaded->config.binds, [](const Konveyor::Config::Bind &bind) {
            return bind.action.name == QStringLiteral("toggle-overview") && bind.keyText == QStringLiteral("W");
        }));
    }

    void anExistingModWBindIsKept()
    {
        const QString text = QStringLiteral("binds {\n    Mod+W { close-window; }\n}\n");
        const QString result = applied(QStringLiteral("overview-bind"), text);
        const auto loaded = Konveyor::Config::loadString(result, fileName);
        QVERIFY2(loaded.has_value(), qPrintable(result));
        QCOMPARE(loaded->config.binds.size(), 1);
        QCOMPARE(loaded->config.binds.first().action.name, QStringLiteral("close-window"));
    }

    void thePinchMigrationRunsBeforeTheOthers() { QCOMPARE(configMigrations().first().id, QStringLiteral("pinch-zoom")); }
};

QTEST_MAIN(TestSettingsMigrationOverview)
#include "test_settings_migration_overview.moc"
