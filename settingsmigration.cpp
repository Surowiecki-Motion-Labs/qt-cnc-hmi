#include "settingsmigration.h"

StreamSettings migrateLegacyStreamSettings(int storedVersion, StreamSettings values)
{
    if (storedVersion >= kCurrentSettingsVersion)
    {
        return values;
    }

    /* Only exact legacy defaults are remapped; custom values stay untouched. */
    if (values.streamChunkSize == 16)
    {
        values.streamChunkSize = 32;
    }
    if (values.streamRefillThreshold == 16)
    {
        values.streamRefillThreshold = 1;
    }
    if (values.addDelayMs == 8)
    {
        values.addDelayMs = 2;
    }

    return values;
}
