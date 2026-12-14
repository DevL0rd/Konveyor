#include "layout/engine/windowmemory.h"

#include <QJsonDocument>
#include <QTest>

using namespace Konveyor::Layout;

namespace
{

RememberedWindow parsed(const QByteArray &entry)
{
    const QJsonObject json {{QStringLiteral("app"), QJsonDocument::fromJson(entry).object()}};
    return windowMemoryFromJson(json).value(QStringLiteral("app"));
}

}

class TestLayoutMemoryJson : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void damagedSizesAndPositionsAreDroppedPiece_data()
    {
        QTest::addColumn<QByteArray>("entry");
        QTest::newRow("one number") << QByteArray(R"({"floating-size": [10]})");
        QTest::newRow("three numbers") << QByteArray(R"({"floating-size": [10, 10, 10]})");
        QTest::newRow("text height") << QByteArray(R"({"floating-size": [10, "b"]})");
        QTest::newRow("zero height") << QByteArray(R"({"floating-size": [10, 0]})");
        QTest::newRow("zero width") << QByteArray(R"({"floating-size": [0, 10]})");
        QTest::newRow("huge width") << QByteArray(R"({"floating-size": [200000, 10]})");
        QTest::newRow("huge height") << QByteArray(R"({"floating-size": [10, 200000]})");
        QTest::newRow("native one number") << QByteArray(R"({"native-size": [10]})");
        QTest::newRow("native text width") << QByteArray(R"({"native-size": ["a", 10]})");
        QTest::newRow("native huge") << QByteArray(R"({"native-size": [200000, 200000]})");
        QTest::newRow("position one number") << QByteArray(R"({"floating-position": [1]})");
        QTest::newRow("position text y") << QByteArray(R"({"floating-position": [1, "b"]})");
        QTest::newRow("position text x") << QByteArray(R"({"floating-position": ["a", 1]})");
        QTest::newRow("position not an array") << QByteArray(R"({"floating-position": 5})");
        QTest::newRow("width missing value") << QByteArray(R"({"column-width": {"proportion": true}})");
        QTest::newRow("width not an object") << QByteArray(R"({"column-width": 5})");
    }

    void damagedSizesAndPositionsAreDroppedPiece()
    {
        QFETCH(QByteArray, entry);
        QCOMPARE(parsed(entry), RememberedWindow());
    }

    void validPiecesSurviveBesideDamagedOnes()
    {
        const RememberedWindow entry = parsed(
            R"({"floating-size": [400, 300], "native-size": [10], "floating-position": [5, 6], "column-width": {"proportion": false, "value": 700}})");
        QCOMPARE(entry.floatingSize, std::optional<QSize>(QSize(400, 300)));
        QVERIFY(!entry.nativeSize);
        QCOMPARE(entry.floatingPosition, std::optional<QPointF>(QPointF(5, 6)));
        QCOMPARE(entry.columnWidth, std::optional<ColumnWidth>(ColumnWidth::fixed(700)));
    }

    void sizesAtTheLimitsAreKept()
    {
        QCOMPARE(parsed(R"({"floating-size": [1, 1]})").floatingSize, std::optional<QSize>(QSize(1, 1)));
        QCOMPARE(parsed(R"({"native-size": [100000, 100000]})").nativeSize, std::optional<QSize>(QSize(100000, 100000)));
        QCOMPARE(parsed(R"({"column-width": {"proportion": true, "value": 10000}})").columnWidth,
            std::optional<ColumnWidth>(ColumnWidth::proportion(10000)));
        QCOMPARE(parsed(R"({"column-width": {"proportion": false, "value": 1}})").columnWidth,
            std::optional<ColumnWidth>(ColumnWidth::fixed(1)));
    }
};

QTEST_APPLESS_MAIN(TestLayoutMemoryJson)
#include "test_layout_memoryjson.moc"
