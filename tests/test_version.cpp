#include <QtTest/QtTest>

#include "hmiversion.h"

class TestVersion : public QObject
{
    Q_OBJECT

private slots:
    void versionIsOneThreeZero();
};

void TestVersion::versionIsOneThreeZero()
{
    QCOMPARE(HMI_VERSION_MAJOR, 1);
    QCOMPARE(HMI_VERSION_MINOR, 3);
    QCOMPARE(HMI_VERSION_PATCH, 0);
    QCOMPARE(QStringLiteral(HMI_VERSION_STRING), QStringLiteral("1.3.0"));
}

QTEST_APPLESS_MAIN(TestVersion)
#include "test_version.moc"
