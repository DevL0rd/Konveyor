#include "../../dbus/privatebus.h"
#include "controldriver.h"
#include "ipc/dbusnames.h"

#include <QQuickItem>

using namespace Konveyor::Settings::Testing;
using Konveyor::Test::FakeService;
using Konveyor::Test::PrivateSession;

class TestSettingsControlsOverviewQml : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_bus.start());
        QVERIFY(m_home.setUp());
    }

    void controls_data();
    void controls() { runControl(m_home); }

    void statusRows_data();
    void statusRows();
    void statusRowsWaitForTheCompositor();

private:
    QStringList shownStatusRows(QQmlEngine &engine);

    PrivateSession m_bus;
    SettingsHome m_home;
};

namespace
{

const QStringList statusRowNames {QStringLiteral("noOpenGLStatus"), QStringLiteral("kdeOverviewStatus"), QStringLiteral("kdeZoomStatus")};

FakeService::Handler answeringStatus(const QString &status)
{
    return [status](const QDBusMessage &message) {
        const QHash<QString, QString> answers {
            {QStringLiteral("Windows"), QStringLiteral("[]")},
            {QStringLiteral("Outputs"), QStringLiteral(R"([{"name":"DP-1","logical":{"x":0,"y":0,"width":1920,"height":1080}}])")},
            {QStringLiteral("Workspaces"), QStringLiteral("[]")},
            {QStringLiteral("OverviewStatus"), status},
        };
        return message.createReply(answers.value(message.member()));
    };
}

}

QStringList TestSettingsControlsOverviewQml::shownStatusRows(QQmlEngine &engine)
{
    m_home.resetConfig(std::nullopt);
    QString error;
    const std::unique_ptr<QObject> driver = m_home.create(engine, ControlDriver.toByteArray(), &error);
    if (!driver) {
        qWarning("%s", qPrintable(error));
        return {QStringLiteral("no driver")};
    }
    if (!QTest::qWaitForWindowExposed(qobject_cast<QQuickWindow *>(driver.get()))) {
        return {QStringLiteral("no window")};
    }
    QVariant opened;
    QMetaObject::invokeMethod(driver.get(), "open", Q_RETURN_ARG(QVariant, opened), Q_ARG(QVariant, QStringLiteral("OverviewPage")),
        Q_ARG(QVariant, QVariantMap()));
    QObject *page = driver->property("page").value<QObject *>();
    if (!opened.toBool() || !page) {
        return {QStringLiteral("no page")};
    }
    QStringList shown;
    for (const QString &name : statusRowNames) {
        const QQuickItem *row = page->findChild<QQuickItem *>(name);
        if (!row) {
            return {QStringLiteral("missing ") + name};
        }
        if (row->isVisible()) {
            shown.append(name);
        }
    }
    return shown;
}

void TestSettingsControlsOverviewQml::statusRows_data()
{
    QTest::addColumn<QString>("status");
    QTest::addColumn<QStringList>("shown");
    QTest::newRow("everything there") << R"({"enabled":true,"kde_zoom":true,"kde_overview":true,"opengl":true})" << QStringList {};
    QTest::newRow("no opengl") << R"({"enabled":true,"kde_zoom":true,"kde_overview":true,"opengl":false})"
                               << QStringList {QStringLiteral("noOpenGLStatus")};
    QTest::newRow("no kde overview") << R"({"enabled":true,"kde_zoom":true,"kde_overview":false,"opengl":true})"
                                     << QStringList {QStringLiteral("kdeOverviewStatus")};
    QTest::newRow("no kde zoom") << R"({"enabled":true,"kde_zoom":false,"kde_overview":true,"opengl":true})"
                                 << QStringList {QStringLiteral("kdeZoomStatus")};
    QTest::newRow("nothing there") << R"({"enabled":true,"kde_zoom":false,"kde_overview":false,"opengl":false})" << statusRowNames;
}

void TestSettingsControlsOverviewQml::statusRows()
{
    QFETCH(QString, status);
    QFETCH(QStringList, shown);
    FakeService service(Konveyor::Ipc::dbusService, Konveyor::Ipc::dbusPath, answeringStatus(status));
    QVERIFY(service.start(m_bus.address()));
    WarningLog log;
    QQmlEngine engine;
    QCOMPARE(shownStatusRows(engine), shown);
    QCOMPARE(log.take(), QStringList {});
}

void TestSettingsControlsOverviewQml::statusRowsWaitForTheCompositor()
{
    WarningLog log;
    QQmlEngine engine;
    QCOMPARE(shownStatusRows(engine), QStringList {});
    QCOMPARE(log.take(), QStringList {});
}

void TestSettingsControlsOverviewQml::controls_data()
{
    addControlColumns();
    addControl("overview off",
        {"OverviewPage", "Zoom out to every workspace", "switched", "[false]", "overview", R"({"children":["off"]})",
            "overview { on; }\n"});
    addControl("overview on",
        {"OverviewPage", "Zoom out to every workspace", "switched", "[true]", "overview", R"({"children":["zoom","on"]})",
            "overview { off; zoom 0.4; }\n"});
    addControl("overview zoom", {"OverviewPage", "Overview size", "edited", "[35.2]", "overview/zoom", R"({"args":[0.35]})"});
    addControl("card gap", {"OverviewPage", "Space between cards", "edited", "[30.4]", "overview/card-gap", R"({"args":[30]})"});
    addControl("card radius", {"OverviewPage", "Card corners", "edited", "[20.4]", "overview/card-radius", R"({"args":[20]})"});
    addControl("backdrop dim", {"OverviewPage", "Dim the background", "edited", "[62.4]", "overview/backdrop-dim", R"({"args":[0.62]})"});
    addControl("offscreen indicators off",
        {"OverviewPage", "Point to windows off the screen", "switched", "[false]", "overview/offscreen-indicators", R"({"args":[false]})"});
    addControl(
        "magnifier off", {"OverviewPage", "Magnify past the workspace", "switched", "[false]", "zoom/magnifier", R"({"args":[false]})"});
    addControl("magnifier on",
        {"OverviewPage", "Magnify past the workspace", "switched", "[true]", "zoom/magnifier", R"({"args":[true]})",
            "zoom { magnifier false; }\n"});
    addControl(
        "touchpad speed", {"OverviewPage", "Touchpad zoom speed", "edited", "[0.00604]", "zoom/touchpad-speed", R"({"args":[0.006]})"});
    addControl("minimap off",
        {"OverviewPage", "Show a minimap while holding Meta", "switched", "[false]", "minimap", R"({"children":["delay-ms","off"]})",
            "minimap { on; delay-ms 150; }\n"});
    addControl("minimap on",
        {"OverviewPage", "Show a minimap while holding Meta", "switched", "[true]", "minimap", R"({"children":["on"]})",
            "minimap { off; }\n"});
    addControl(
        "minimap delay", {"OverviewPage", "Hold before the minimap shows", "edited", "[150.4]", "minimap/delay-ms", R"({"args":[150]})"});
    addControl("minimap size", {"OverviewPage", "Minimap size", "edited", "[33.4]", "minimap/size", R"({"args":[0.33]})"});
    addControl("minimap outlines",
        {"OverviewPage", "Windows in the minimap", "chosen", R"(["outlines"])", "minimap/windows", R"({"args":["outlines"]})"});
    addControl("minimap hint off",
        {"OverviewPage", "Show the overview shortcut", "switched", "[false]", "minimap/shortcut-hint", R"({"args":[false]})"});
}

QTEST_MAIN(TestSettingsControlsOverviewQml)
#include "test_settings_controls_overview_qml.moc"
