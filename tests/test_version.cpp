#include <QtTest/QtTest>

#include "hmiversion.h"

class TestVersion : public QObject
{
    Q_OBJECT

private slots:
    void versionIsOneFourZero();
};

void TestVersion::versionIsOneFourZero()
{
    QCOMPARE(HMI_VERSION_MAJOR, 1);
    QCOMPARE(HMI_VERSION_MINOR, 4);
    QCOMPARE(HMI_VERSION_PATCH, 0);
    QCOMPARE(QStringLiteral(HMI_VERSION_STRING), QStringLiteral("1.4.0"));
}

QTEST_APPLESS_MAIN(TestVersion)
#include "test_version.moc"
