#include <QtTest/QtTest>

#include "settingsmigration.h"

class TestSettingsMigration : public QObject
{
    Q_OBJECT

private slots:
    void legacyDefaultsAreMigrated();
    void customValuesArePreserved();
    void alreadyMigratedSettingsAreUntouched();
    void versionZeroIsTreatedAsLegacy();
};

void TestSettingsMigration::legacyDefaultsAreMigrated()
{
    StreamSettings legacy;
    legacy.initialChunkSize = 32;
    legacy.streamChunkSize = 16;
    legacy.streamRefillThreshold = 16;
    legacy.addDelayMs = 8;

    const StreamSettings out = migrateLegacyStreamSettings(1, legacy);

    QCOMPARE(out.initialChunkSize, 32);
    QCOMPARE(out.streamChunkSize, 32);
    QCOMPARE(out.streamRefillThreshold, 1);
    QCOMPARE(out.addDelayMs, 2);
}

void TestSettingsMigration::customValuesArePreserved()
{
    StreamSettings custom;
    custom.initialChunkSize = 8;
    custom.streamChunkSize = 12;
    custom.streamRefillThreshold = 4;
    custom.addDelayMs = 3;

    const StreamSettings out = migrateLegacyStreamSettings(1, custom);

    QCOMPARE(out.initialChunkSize, 8);
    QCOMPARE(out.streamChunkSize, 12);
    QCOMPARE(out.streamRefillThreshold, 4);
    QCOMPARE(out.addDelayMs, 3);
}

void TestSettingsMigration::alreadyMigratedSettingsAreUntouched()
{
    StreamSettings deliberate;
    deliberate.initialChunkSize = 16;
    deliberate.streamChunkSize = 16;
    deliberate.streamRefillThreshold = 16;
    deliberate.addDelayMs = 8;

    const StreamSettings out = migrateLegacyStreamSettings(kCurrentSettingsVersion, deliberate);

    QCOMPARE(out.initialChunkSize, 16);
    QCOMPARE(out.streamChunkSize, 16);
    QCOMPARE(out.streamRefillThreshold, 16);
    QCOMPARE(out.addDelayMs, 8);
}

void TestSettingsMigration::versionZeroIsTreatedAsLegacy()
{
    StreamSettings legacy;
    legacy.streamChunkSize = 16;
    legacy.streamRefillThreshold = 16;
    legacy.addDelayMs = 8;

    const StreamSettings out = migrateLegacyStreamSettings(0, legacy);

    QCOMPARE(out.streamChunkSize, 32);
    QCOMPARE(out.streamRefillThreshold, 1);
    QCOMPARE(out.addDelayMs, 2);
}

QTEST_APPLESS_MAIN(TestSettingsMigration)
#include "test_settingsmigration.moc"
