#ifndef SETTINGSMIGRATION_H
#define SETTINGSMIGRATION_H

/*
 * Migrates legacy QSettings values from HMI <= 1.2 (where addDelayMs = 8 ms,
 * streamChunkSize = 16, refillThreshold = 16 were the defaults) to the
 * streaming defaults introduced in 1.2. Custom user values are preserved.
 */
struct StreamSettings
{
    int initialChunkSize = 32;
    int streamChunkSize = 32;
    int streamRefillThreshold = 1;
    int addDelayMs = 2;
};

constexpr int kCurrentSettingsVersion = 2;

StreamSettings migrateLegacyStreamSettings(int storedVersion, StreamSettings values);

#endif // SETTINGSMIGRATION_H
