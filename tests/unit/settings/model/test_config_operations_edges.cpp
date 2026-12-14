#include "document/configdocument.h"
#include "document/configoperations.h"

#include <KConfigGroup>
#include <KSharedConfig>

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonObject>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

using Konveyor::Settings::applyConfigOperations;
using Konveyor::Settings::applyTaskbarOperations;
using Konveyor::Settings::ConfigDocument;
using Konveyor::Settings::validateTaskbarOperations;

namespace
{

QJsonObject batchOf(const QJsonObject &operation)
{
    return QJsonObject {{QStringLiteral("config"), QJsonArray {operation}}};
}

QJsonObject node(const QString &name, const QJsonArray &args = {}, const QJsonObject &props = {})
{
    return QJsonObject {{QStringLiteral("name"), name}, {QStringLiteral("args"), args}, {QStringLiteral("props"), props}};
}

QJsonObject collection(
    const QString &key, const QJsonArray &nodes, const QString &parent = QString(), const QString &name = QStringLiteral("bind"))
{
    return QJsonObject {{QStringLiteral("op"), QStringLiteral("setCollection")}, {QStringLiteral("parent"), parent},
        {QStringLiteral("name"), name}, {QStringLiteral("key"), key}, {QStringLiteral("nodes"), nodes}};
}

}

class TestConfigOperationsEdges : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void nullAndFractionalAndHugeArgumentsKeepTheirKind()
    {
        const auto edited = applyConfigOperations(QStringLiteral("layout {\n}\n"),
            batchOf(QJsonObject {{QStringLiteral("op"), QStringLiteral("setValue")}, {QStringLiteral("path"), QStringLiteral("layout/mix")},
                {QStringLiteral("args"), QJsonArray {QJsonValue(QJsonValue::Null), 1.5, 3000000000.0, -3000000000.0, 7}}}));
        QVERIFY2(edited, qPrintable(edited ? QString() : edited.error()));
        QVERIFY2(edited->contains(QStringLiteral("mix null 1.5 3000000000 -3000000000 7")), qPrintable(*edited));
    }

    void anOperationNeedsAPathWhenItEditsOne()
    {
        for (const QString &op : {QStringLiteral("setValue"), QStringLiteral("setFlag"), QStringLiteral("setToggle"),
                 QStringLiteral("setNode"), QStringLiteral("remove")}) {
            const auto edited = applyConfigOperations(QStringLiteral("layout {\n}\n"), batchOf(QJsonObject {{QStringLiteral("op"), op}}));
            QVERIFY(!edited);
            QCOMPARE(edited.error(), op + QStringLiteral(" needs a path"));
        }
    }

    void aConfigOperationMustBeAnObject()
    {
        const auto edited
            = applyConfigOperations(QStringLiteral("layout {\n}\n"), QJsonObject {{QStringLiteral("config"), QJsonArray {1}}});
        QVERIFY(!edited);
        QCOMPARE(edited.error(), QStringLiteral("a config operation must be an object"));
    }

    void setFlagDisabledRemovesTheFlag()
    {
        const auto edited = applyConfigOperations(QStringLiteral("disable-minimize\nlayout {\n}\n"),
            batchOf(QJsonObject {{QStringLiteral("op"), QStringLiteral("setFlag")},
                {QStringLiteral("path"), QStringLiteral("disable-minimize")}, {QStringLiteral("enabled"), false}}));
        QVERIFY2(edited, qPrintable(edited ? QString() : edited.error()));
        QVERIFY(!edited->contains(QStringLiteral("disable-minimize")));
        QVERIFY(edited->contains(QStringLiteral("layout")));
    }

    void setToggleReplacesTheStaleChild()
    {
        const auto edited = applyConfigOperations(QStringLiteral("animations {\n    off\n}\n"),
            batchOf(QJsonObject {{QStringLiteral("op"), QStringLiteral("setToggle")},
                {QStringLiteral("path"), QStringLiteral("animations")}, {QStringLiteral("enabled"), true}}));
        QVERIFY2(edited, qPrintable(edited ? QString() : edited.error()));
        QVERIFY(edited->contains(QStringLiteral("on")));
        QVERIFY(!edited->contains(QStringLiteral("off")));
    }

    void everyOperationReportsADocumentThatDoesNotParse()
    {
        const QString broken = QStringLiteral("layout {\n");
        const QList<QJsonObject> operations {
            QJsonObject {{QStringLiteral("op"), QStringLiteral("setValue")}, {QStringLiteral("path"), QStringLiteral("layout/gaps")}},
            QJsonObject {{QStringLiteral("op"), QStringLiteral("setFlag")}, {QStringLiteral("path"), QStringLiteral("flag")},
                {QStringLiteral("enabled"), false}},
            QJsonObject {{QStringLiteral("op"), QStringLiteral("setFlag")}, {QStringLiteral("path"), QStringLiteral("flag")},
                {QStringLiteral("enabled"), true}},
            QJsonObject {{QStringLiteral("op"), QStringLiteral("setToggle")}, {QStringLiteral("path"), QStringLiteral("animations")},
                {QStringLiteral("enabled"), true}},
            QJsonObject {{QStringLiteral("op"), QStringLiteral("setNode")}, {QStringLiteral("path"), QStringLiteral("layout")},
                {QStringLiteral("node"), node(QStringLiteral("layout"))}},
            QJsonObject {{QStringLiteral("op"), QStringLiteral("remove")}, {QStringLiteral("path"), QStringLiteral("layout")}},
            collection(QStringLiteral("index"), QJsonArray {node(QStringLiteral("bind"))}),
        };
        for (const QJsonObject &operation : operations) {
            const auto edited = applyConfigOperations(broken, batchOf(operation));
            QVERIFY2(!edited, qPrintable(operation.value(QStringLiteral("op")).toString()));
            QVERIFY(!edited.error().isEmpty());
        }
    }

    void setNodeRejectsAMalformedNode()
    {
        const auto check = [](const QJsonValue &value, const QString &message) {
            QJsonObject operation {{QStringLiteral("op"), QStringLiteral("setNode")}, {QStringLiteral("path"), QStringLiteral("layout")}};
            if (!value.isUndefined()) {
                operation.insert(QStringLiteral("node"), value);
            }
            const auto edited = applyConfigOperations(QStringLiteral("layout {\n}\n"), batchOf(operation));
            QVERIFY(!edited);
            QCOMPARE(edited.error(), message);
        };
        check(QJsonValue(QJsonValue::Undefined), QStringLiteral("a node must be an object"));
        check(QJsonValue(5), QStringLiteral("a node must be an object"));
        check(node(QString()), QStringLiteral("a node needs a name"));
        check(QJsonObject {{QStringLiteral("name"), QStringLiteral("layout")}, {QStringLiteral("children"), QJsonArray {QJsonValue(5)}}},
            QStringLiteral("a node must be an object"));
    }

    void setNodeWritesNestedChildren()
    {
        const auto edited = applyConfigOperations(QStringLiteral("layout {\n}\n"),
            batchOf(QJsonObject {{QStringLiteral("op"), QStringLiteral("setNode")}, {QStringLiteral("path"), QStringLiteral("layout")},
                {QStringLiteral("node"),
                    QJsonObject {{QStringLiteral("name"), QStringLiteral("layout")},
                        {QStringLiteral("children"), QJsonArray {node(QStringLiteral("gaps"), QJsonArray {4})}}}}}));
        QVERIFY2(edited, qPrintable(edited ? QString() : edited.error()));
        QVERIFY(edited->contains(QStringLiteral("gaps 4")));
    }

    void collectionNeedsANameAndASupportedKey()
    {
        for (const QJsonObject &operation : {collection(QStringLiteral("index"), {}, QString(), QString()),
                 collection(QStringLiteral("color"), {}), collection(QString(), {})}) {
            const auto edited = applyConfigOperations(QStringLiteral("layout {\n}\n"), batchOf(operation));
            QVERIFY(!edited);
            QCOMPARE(edited.error(), QStringLiteral("setCollection needs a name and a supported key"));
        }
    }

    void collectionRejectsAMalformedNode()
    {
        const auto edited
            = applyConfigOperations(QStringLiteral("layout {\n}\n"), batchOf(collection(QStringLiteral("name"), QJsonArray {1})));
        QVERIFY(!edited);
        QCOMPARE(edited.error(), QStringLiteral("a node must be an object"));
    }

    void collectionMatchesNodesByName()
    {
        const QString text = QStringLiteral("rule \"a\" 1\nrule \"b\" 2\nrule \"c\" 3\n");
        const auto edited = applyConfigOperations(text,
            batchOf(collection(QStringLiteral("name"),
                QJsonArray {node(QStringLiteral("rule"), QJsonArray {QStringLiteral("a")}),
                    node(QStringLiteral("rule"), QJsonArray {QStringLiteral("a")})},
                QString(), QStringLiteral("rule"))));
        QVERIFY2(edited, qPrintable(edited ? QString() : edited.error()));
        QCOMPARE(edited->count(QStringLiteral("rule")), 2);
    }

    void collectionMatchesNodesByTheirFirstArgument()
    {
        const QString text = QStringLiteral("bind \"F1\" 1\nbind \"F2\" 2\nbind \"F3\" 3\n");
        const auto edited = applyConfigOperations(text,
            batchOf(collection(QStringLiteral("args.0"),
                QJsonArray {node(QStringLiteral("bind"), QJsonArray {QStringLiteral("F3"), 30}),
                    node(QStringLiteral("bind"), QJsonArray {QStringLiteral("F9"), 90}),
                    node(QStringLiteral("bind"), QJsonArray {QStringLiteral("F1"), 10})})));
        QVERIFY2(edited, qPrintable(edited ? QString() : edited.error()));
        QVERIFY(edited->contains(QStringLiteral("bind \"F3\" 30")));
        QVERIFY(edited->contains(QStringLiteral("bind \"F1\" 10")));
        QVERIFY(edited->contains(QStringLiteral("bind \"F9\" 90")));
        QVERIFY(!edited->contains(QStringLiteral("bind \"F2\"")));
        QVERIFY(edited->indexOf(QStringLiteral("F3")) < edited->indexOf(QStringLiteral("F9")));
    }

    void collectionKeepsOldNodesOutOfTheWayOfDuplicates()
    {
        const QString text = QStringLiteral("bind \"F1\" 1\n");
        const auto edited = applyConfigOperations(text,
            batchOf(collection(QStringLiteral("args.0"),
                QJsonArray {node(QStringLiteral("bind"), QJsonArray {QStringLiteral("F1"), 10}),
                    node(QStringLiteral("bind"), QJsonArray {QStringLiteral("F1"), 11})})));
        QVERIFY2(edited, qPrintable(edited ? QString() : edited.error()));
        QCOMPARE(edited->count(QStringLiteral("bind \"F1\"")), 2);
        QVERIFY(edited->contains(QStringLiteral("bind \"F1\" 10")));
        QVERIFY(edited->contains(QStringLiteral("bind \"F1\" 11")));
    }

    void collectionWithTheWildcardNameReplacesEveryChild()
    {
        const QString text = QStringLiteral("outer {\n    a 1\n    b 2\n    a 3\n}\n");
        const auto edited = applyConfigOperations(text,
            batchOf(collection(QStringLiteral("name"),
                QJsonArray {node(QStringLiteral("b"), QJsonArray {20}), node(QStringLiteral("c"), QJsonArray {40})},
                QStringLiteral("outer"), QStringLiteral("*"))));
        QVERIFY2(edited, qPrintable(edited ? QString() : edited.error()));
        QVERIFY(edited->contains(QStringLiteral("b 20")));
        QVERIFY(edited->contains(QStringLiteral("c 40")));
        QVERIFY(!edited->contains(QStringLiteral("a 1")));
        QVERIFY(!edited->contains(QStringLiteral("a 3")));
    }

    void collectionCreatesAMissingParent()
    {
        const auto edited = applyConfigOperations(QStringLiteral("layout {\n}\n"),
            batchOf(
                collection(QStringLiteral("index"), QJsonArray {node(QStringLiteral("bind"), QJsonArray {1})}, QStringLiteral("nosuch"))));
        QVERIFY2(edited, qPrintable(edited ? QString() : edited.error()));
        QVERIFY(edited->contains(QStringLiteral("nosuch")));
        QVERIFY(edited->contains(QStringLiteral("bind 1")));
    }

    void collectionRemovingEverythingEmptiesIt()
    {
        const auto edited
            = applyConfigOperations(QStringLiteral("bind 1\nbind 2\nlayout {\n}\n"), batchOf(collection(QStringLiteral("index"), {})));
        QVERIFY2(edited, qPrintable(edited ? QString() : edited.error()));
        QVERIFY(!edited->contains(QStringLiteral("bind")));
        QVERIFY(edited->contains(QStringLiteral("layout")));
    }

    void childPathsOfAnUnknownOrInvalidParentAreEmpty()
    {
        const ConfigDocument document(QStringLiteral("outer {\n    a 1\n}\n"));
        QVERIFY(document.allChildPaths(QStringLiteral("nosuch")).isEmpty());
        QVERIFY(document.allChildPaths(QStringLiteral("outer/")).isEmpty());
        QVERIFY(document.childPaths(QStringLiteral("nosuch"), QStringLiteral("a")).isEmpty());
        QCOMPARE(document.allChildPaths(QStringLiteral("outer")).size(), 1);
        QCOMPARE(document.allChildPaths(QString()).size(), 1);
    }

    void taskbarSettingsAreValidatedAgainstTheirDeclaredType()
    {
        const auto check = [](const QString &key, const QJsonValue &value) {
            return validateTaskbarOperations(QJsonObject {{QStringLiteral("taskbar"), QJsonObject {{key, value}}}});
        };
        QVERIFY(check(QStringLiteral("iconSize"), 1e12).error().contains(QStringLiteral("integer")));
        QVERIFY(check(QStringLiteral("launchers"), QStringLiteral("x")).error().contains(QStringLiteral("invalid value")));
        QVERIFY(check(QStringLiteral("showApps"), QJsonArray {}).error().contains(QStringLiteral("invalid value")));
        QVERIFY(validateTaskbarOperations(QJsonObject {}));
    }

    void applyingInvalidTaskbarSettingsWritesNothing()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        qputenv("XDG_CONFIG_HOME", dir.path().toUtf8());
        const auto written
            = applyTaskbarOperations(QJsonObject {{QStringLiteral("taskbar"), QJsonObject {{QStringLiteral("noSuchKey"), 1}}}});
        QVERIFY(!written);
        QVERIFY(written.error().contains(QStringLiteral("unknown taskbar setting")));
        QVERIFY(!QFile::exists(dir.path() + QStringLiteral("/konveyor/taskbarrc")));
        QVERIFY(applyTaskbarOperations(QJsonObject {}));
    }

    void anUnwritableTaskbarConfigIsReported()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        qputenv("XDG_CONFIG_HOME", dir.path().toUtf8());
        QVERIFY(QDir().mkpath(dir.path() + QStringLiteral("/konveyor")));
        QVERIFY(QFile::setPermissions(dir.path() + QStringLiteral("/konveyor"), QFileDevice::ReadOwner | QFileDevice::ExeOwner));
        const auto written
            = applyTaskbarOperations(QJsonObject {{QStringLiteral("taskbar"), QJsonObject {{QStringLiteral("iconSize"), 40}}}});
        QVERIFY(QFile::setPermissions(
            dir.path() + QStringLiteral("/konveyor"), QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
        QVERIFY(!written);
        QVERIFY(written.error().contains(QStringLiteral("Could not write")));
    }
};

QTEST_MAIN(TestConfigOperationsEdges)

#include "test_config_operations_edges.moc"
