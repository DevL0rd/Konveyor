#include "fakekonveyor.h"

#include <QDBusMessage>
#include <QProcess>
#include <QTest>

#include <memory>

using Konveyor::Test::FakeKonveyor;
using Konveyor::Test::PrivateSession;
using Konveyor::Test::ProgramResult;
using Konveyor::Test::writeFile;

class TestCliRunningKonveyor : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init()
    {
        m_session = std::make_unique<PrivateSession>();
        QVERIFY(m_session->start());
    }

    void cleanup() { m_session.reset(); }

    void configSetGoesThroughARunningKonveyor()
    {
        FakeKonveyor running;
        running.reply(QStringLiteral("SetConfig"), QString());
        QVERIFY(running.start(m_session->address()));
        const QString operations = m_session->dir(QStringLiteral("home")) + QStringLiteral("/live.json");
        QVERIFY(writeFile(operations, R"({"config":[{"op":"setValue","path":"layout/gaps","args":[7]}]})"));
        const ProgramResult result
            = konveyor({QStringLiteral("config"), QStringLiteral("set"), QStringLiteral("--operations"), operations});
        QCOMPARE(result.err, QString());
        QCOMPARE(result.exitCode, 0);
        const QList<QDBusMessage> calls = running.calls(QStringLiteral("SetConfig"));
        QCOMPARE(calls.size(), 1);
        QCOMPARE(calls.constFirst().arguments().constFirst().toString(),
            QStringLiteral(R"({"config":[{"args":[7],"op":"setValue","path":"layout/gaps"}]})"));
    }

    void configSetShowsWhatARunningKonveyorRefused()
    {
        FakeKonveyor running;
        running.reply(QStringLiteral("SetConfig"), QStringLiteral("layout/gaps is out of range"));
        QVERIFY(running.start(m_session->address()));
        const QString operations = m_session->dir(QStringLiteral("home")) + QStringLiteral("/refused.json");
        QVERIFY(writeFile(operations, R"({"config":[{"op":"setValue","path":"layout/gaps","args":[7]}]})"));
        const ProgramResult result
            = konveyor({QStringLiteral("config"), QStringLiteral("set"), QStringLiteral("--operations"), operations});
        QCOMPARE(result.exitCode, 1);
        QCOMPARE(result.err, QStringLiteral("Error: layout/gaps is out of range\n"));
    }

    void configSetReportsARunningKonveyorThatCannotBeCalled()
    {
        FakeKonveyor running;
        QVERIFY(running.start(m_session->address()));
        const QString operations = m_session->dir(QStringLiteral("home")) + QStringLiteral("/nocall.json");
        QVERIFY(writeFile(operations, R"({"config":[{"op":"setValue","path":"layout/gaps","args":[7]}]})"));
        const ProgramResult result
            = konveyor({QStringLiteral("config"), QStringLiteral("set"), QStringLiteral("--operations"), operations});
        QCOMPARE(result.exitCode, 1);
        QVERIFY2(result.err.startsWith(QStringLiteral("Error: Konveyor could not apply the settings: ")), qPrintable(result.err));
    }

    void configSetRefusesAFileWhileKonveyorRuns()
    {
        FakeKonveyor running;
        running.reply(QStringLiteral("SetConfig"), QString());
        QVERIFY(running.start(m_session->address()));
        const QString config = m_session->dir(QStringLiteral("home")) + QStringLiteral("/running.kdl");
        QVERIFY(writeFile(config, "layout {\n    gaps 16\n}\n"));
        const QString operations = m_session->dir(QStringLiteral("home")) + QStringLiteral("/running.json");
        QVERIFY(writeFile(operations, R"({"config":[{"op":"setValue","path":"layout/gaps","args":[7]}]})"));
        const ProgramResult result = konveyor({QStringLiteral("config"), QStringLiteral("set"), QStringLiteral("--operations"), operations,
            QStringLiteral("--file"), config});
        QCOMPARE(result.exitCode, 1);
        QVERIFY(result.err.contains(QStringLiteral("--file cannot be used while Konveyor is running")));
        QVERIFY(running.calls(QStringLiteral("SetConfig")).isEmpty());
    }

private:
    ProgramResult konveyor(const QStringList &arguments) const { return m_session->run(QStringLiteral(KONVEYOR_CLI), arguments); }

    std::unique_ptr<PrivateSession> m_session;
};

QTEST_GUILESS_MAIN(TestCliRunningKonveyor)
#include "test_cli_running_konveyor.moc"
