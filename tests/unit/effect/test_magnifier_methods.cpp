#include "overview/magnifierbridge.h"

#include <QObject>
#include <QTest>

class TestMagnifierMethods : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void findsADeclaredMethod() { QVERIFY(Konveyor::hasMethodNamed(&QObject::staticMetaObject, "deleteLater")); }

    void reportsAMissingMethod() { QVERIFY(!Konveyor::hasMethodNamed(&QObject::staticMetaObject, "zoomTo")); }
};

QTEST_GUILESS_MAIN(TestMagnifierMethods)
#include "test_magnifier_methods.moc"
