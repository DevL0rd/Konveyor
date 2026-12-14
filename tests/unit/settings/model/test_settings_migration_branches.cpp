#include "document/configmigration.h"

#include <QTest>

#include <algorithm>

using namespace Konveyor::Settings;

namespace
{

const QString fileName = QStringLiteral("config.kdl");

QString run(const QString &id, const QString &text, const QString &defaults = QString())
{
    const auto &migrations = configMigrations();
    const auto found = std::ranges::find(migrations, id, &ConfigMigration::id);
    if (found == migrations.end()) {
        return QStringLiteral("<no migration %1>").arg(id);
    }
    const auto result = applyMigration(*found, text, fileName, defaults);
    return result ? *result : QStringLiteral("<error: ") + result.error() + QLatin1Char('>');
}

}

class TestSettingsMigrationBranches : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void pinchZoomRewritesOnlyAToggleOverviewAction()
    {
        const QString both = QStringLiteral("gestures {\n    touchpad {\n        pinch \"toggle-overview\"\n    }\n"
                                            "    touchscreen {\n        pinch \"toggle-overview\"\n    }\n}\n");
        const QString migrated = run(QStringLiteral("pinch-zoom"), both);
        QCOMPARE(migrated.count(QStringLiteral("pinch \"zoom\"")), 2);
        QVERIFY(!migrated.contains(QStringLiteral("toggle-overview")));
    }

    void pinchZoomLeavesOtherPinchNodesAlone()
    {
        const QString text = QStringLiteral("gestures {\n    touchpad {\n        pinch \"toggle-overview\" \"extra\"\n    }\n"
                                            "    touchscreen {\n        pinch 3\n    }\n}\n");
        QCOMPARE(run(QStringLiteral("pinch-zoom"), text), text);
        const QString other = QStringLiteral("gestures {\n    touchpad {\n        pinch \"off\"\n    }\n}\n");
        QCOMPARE(run(QStringLiteral("pinch-zoom"), other), other);
        const QString none = QStringLiteral("gestures {\n}\n");
        QCOMPARE(run(QStringLiteral("pinch-zoom"), none), none);
    }

    void overviewCanvasDropsTheRemovedKeysAndRefreshesTheOldDim()
    {
        const QString shipped = QStringLiteral("overview {\n    backdrop-dim 0.6\n}\n");
        const QString old = QStringLiteral("overview {\n    zoom 0.5\n    card-gap 8\n    card-radius 4\n    backdrop-dim 0.4\n}\n");
        const QString migrated = run(QStringLiteral("overview-canvas"), old, shipped);
        QVERIFY(!migrated.contains(QStringLiteral("zoom")));
        QVERIFY(!migrated.contains(QStringLiteral("card-gap")));
        QVERIFY(!migrated.contains(QStringLiteral("card-radius")));
        QVERIFY(migrated.contains(QStringLiteral("backdrop-dim 0.6")));
    }

    void overviewCanvasKeepsADimTheUserChanged()
    {
        const QString shipped = QStringLiteral("overview {\n    backdrop-dim 0.6\n}\n");
        for (const QString &dim : {QStringLiteral("backdrop-dim 0.3"), QStringLiteral("backdrop-dim 0.4 0.5"),
                 QStringLiteral("backdrop-dim \"dark\""), QStringLiteral("backdrop-dim")}) {
            const QString text = QStringLiteral("overview {\n    %1\n}\n").arg(dim);
            QCOMPARE(run(QStringLiteral("overview-canvas"), text, shipped), text);
        }
        const QString old = QStringLiteral("overview {\n    backdrop-dim 0.4\n}\n");
        QCOMPARE(run(QStringLiteral("overview-canvas"), old, QStringLiteral("overview {\n}\n")), old);
    }

    void replacingABindActionSkipsEveryBindThatIsNotAnExactOldDefault()
    {
        const QString shipped = QStringLiteral("binds {\n    Super+Alt+1 { focus-taskbar-item 1; }\n}\n");
        const QStringList keys {QStringLiteral("Super+Alt+1")};
        const QString action = QStringLiteral("focus-column");
        const QList<QString> untouched {
            QStringLiteral("binds {\n}\n"),
            QStringLiteral("binds {\n    Super+Alt+1 repeat=false { focus-column 1; }\n}\n"),
            QStringLiteral("binds {\n    Super+Alt+1 { spawn \"mine\"; }\n}\n"),
            QStringLiteral("binds {\n    Super+Alt+1 { focus-column 4; }\n}\n"),
        };
        for (const QString &text : untouched) {
            const auto result = replaceBindAction(text, fileName, shipped, keys, action);
            QVERIFY2(result, qPrintable(text + (result ? QString() : result.error())));
            QCOMPARE(*result, text);
        }
        const QString current = QStringLiteral("binds {\n    Super+Alt+1 { focus-column 1; }\n}\n");
        for (const QString &defaults :
            {QString(), QStringLiteral("binds {\n    Super+Alt+1 { focus-taskbar-item 1; focus-taskbar-item 2; }\n}\n")}) {
            const auto result = replaceBindAction(current, fileName, defaults, keys, action);
            QVERIFY(result);
            QCOMPARE(*result, current);
        }
        const auto replaced = replaceBindAction(current, fileName, shipped, keys, action);
        QVERIFY(replaced);
        QCOMPARE(*replaced, QStringLiteral("binds {\n    Super+Alt+1 { focus-taskbar-item 1; }\n}\n"));
    }

    void replacingABindActionRefusesAConfigThatDoesNotLoad()
    {
        const auto result
            = replaceBindAction(QStringLiteral("layout {\n    gaps \"wide\"\n}\n"), fileName, QString(), {}, QStringLiteral("x"));
        QVERIFY(!result);
        QVERIFY(!result.error().isEmpty());
    }
};

QTEST_APPLESS_MAIN(TestSettingsMigrationBranches)

#include "test_settings_migration_branches.moc"
