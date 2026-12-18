#ifndef CNCPROTOCOL_H
#define CNCPROTOCOL_H

#include <QString>
#include <QtGlobal>

/*
 * Pure (UI-independent) protocol parsing and calculation helpers used by the
 * HMI. Kept free of widgets/serial code so they can be unit tested.
 */
namespace cnc
{

struct ProgramStatus
{
    QString state;
    int count = -1;
    int index = -1;
    int freeSlots = -1;
};

struct RtStatus
{
    qint64 xUm = 0;
    qint64 yUm = 0;
    qint64 zUm = 0;

    int busy = 0;
    int alarm = 0;
    int estop = 0;

    int homedX = 0;
    int homedY = 0;
    int homedZ = 0;
    int allHomed = 0;

    bool hasSpindleOn = false;
    int spindleOn = 0;
    bool hasSpindleBaseRpm = false;
    int spindleBaseRpm = 0;
    bool hasSpindleEffectiveRpm = false;
    int spindleEffectiveRpm = 0;
    bool hasSpindleOverridePercent = false;
    int spindleOverridePercent = 0;
    bool hasSpindleDirCw = false;
    int spindleDirCw = 0;

    bool hasSpindlePwm = false;
    int spindlePwmPermille = 0;
    bool hasSpindleEna = false;
    int spindleEna = 0;

    bool hasFaultMask = false;
    int faultMask = 0;

    bool hasFeedBase = false;
    int feedBase = 0;
    bool hasFeedEffective = false;
    int feedEffective = 0;
    bool hasFeedOverridePercent = false;
    int feedOverridePercent = 0;
};

/* Parses "STATUS:<STATE> COUNT=n INDEX=n FREE=n". Returns false for other lines. */
bool parseProgramStatus(const QString &line, ProgramStatus &out);

/* Parses "RTSTATUS:KEY=value;KEY=value;..." (unknown keys such as VER are ignored). */
bool parseRtStatus(const QString &line, RtStatus &out);

/* Formats a micrometre value as millimetres with 3 decimals, e.g. -12345 -> "-12.345". */
QString formatUmAsMm(qint64 um);

/* Logical spindle RPM after applying override percent and min/max limits. */
int effectiveSpindleRpm(int baseRpm, int percent, int minRpm, int maxRpm);

/* JOG feed (mm/min) derived from step distance before feed override adjustment. */
int jogFeedMmMin(int distanceUm, int maxFeedMmMin);

/* JOG feed compensation for the current feed override (FOVR) percent. */
int adjustJogFeedForOverride(int feedMmMin, int feedOverridePercent);

/*
 * Picks the next status poll command. While streaming still needs refill
 * STATUS has priority (never RTSTATUS); otherwise STATUS/RTSTATUS alternate.
 */
QString nextStatusPollCommand(bool streamingActive, bool refillNeeded, bool &toggleRt);

/* Human readable names of FAULT_MASK bits (FLT=), e.g. "ESTOP, LIMIT_X". */
QString faultMaskToString(int faultMask);

/* Formats SPWM/SENA for the spindle hardware UI; empty if both are missing. */
QString formatSpindleHardware(bool hasSpwm, int pwmPermille, bool hasEna, int ena);

} // namespace cnc

#endif // CNCPROTOCOL_H
