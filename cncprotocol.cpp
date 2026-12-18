#include "cncprotocol.h"

#include <QStringList>

namespace cnc
{

bool parseProgramStatus(const QString &line, ProgramStatus &out)
{
    if (!line.startsWith(QStringLiteral("STATUS:")))
    {
        return false;
    }

    out = ProgramStatus();

    const QString payload = line.mid(QStringLiteral("STATUS:").length()).trimmed();
    const QStringList parts = payload.split(' ', Qt::SkipEmptyParts);
    if (parts.isEmpty())
    {
        return false;
    }

    out.state = parts.first();

    for (int i = 1; i < parts.size(); ++i)
    {
        const QString &part = parts.at(i);
        bool ok = false;

        if (part.startsWith(QStringLiteral("COUNT=")))
        {
            const int value = part.mid(QStringLiteral("COUNT=").length()).toInt(&ok);
            if (ok) out.count = value;
        }
        else if (part.startsWith(QStringLiteral("INDEX=")))
        {
            const int value = part.mid(QStringLiteral("INDEX=").length()).toInt(&ok);
            if (ok) out.index = value;
        }
        else if (part.startsWith(QStringLiteral("FREE=")))
        {
            const int value = part.mid(QStringLiteral("FREE=").length()).toInt(&ok);
            if (ok) out.freeSlots = value;
        }
    }

    return true;
}

bool parseRtStatus(const QString &line, RtStatus &out)
{
    if (!line.startsWith(QStringLiteral("RTSTATUS:")))
    {
        return false;
    }

    out = RtStatus();

    const QString payload = line.mid(QStringLiteral("RTSTATUS:").length()).trimmed();
    const QStringList fields = payload.split(';', Qt::SkipEmptyParts);

    for (const QString &field : fields)
    {
        const QString key = field.section('=', 0, 0).trimmed();
        const QString valueText = field.section('=', 1).trimmed();

        if (key.isEmpty())
        {
            continue;
        }

        bool ok = false;
        const qlonglong value = valueText.toLongLong(&ok);
        if (!ok)
        {
            continue;
        }

        if (key == QLatin1String("XU")) out.xUm = value;
        else if (key == QLatin1String("YU")) out.yUm = value;
        else if (key == QLatin1String("ZU")) out.zUm = value;
        else if (key == QLatin1String("BUSY")) out.busy = static_cast<int>(value);
        else if (key == QLatin1String("ALARM")) out.alarm = static_cast<int>(value);
        else if (key == QLatin1String("ESTOP")) out.estop = static_cast<int>(value);
        else if (key == QLatin1String("HX")) out.homedX = static_cast<int>(value);
        else if (key == QLatin1String("HY")) out.homedY = static_cast<int>(value);
        else if (key == QLatin1String("HZ")) out.homedZ = static_cast<int>(value);
        else if (key == QLatin1String("ALL")) out.allHomed = static_cast<int>(value);
        else if (key == QLatin1String("SPON")) { out.hasSpindleOn = true; out.spindleOn = static_cast<int>(value); }
        else if (key == QLatin1String("SBRPM")) { out.hasSpindleBaseRpm = true; out.spindleBaseRpm = static_cast<int>(value); }
        else if (key == QLatin1String("SERPM")) { out.hasSpindleEffectiveRpm = true; out.spindleEffectiveRpm = static_cast<int>(value); }
        else if (key == QLatin1String("SOVR")) { out.hasSpindleOverridePercent = true; out.spindleOverridePercent = static_cast<int>(value); }
        else if (key == QLatin1String("SDIR")) { out.hasSpindleDirCw = true; out.spindleDirCw = static_cast<int>(value); }
        else if (key == QLatin1String("SPWM")) { out.hasSpindlePwm = true; out.spindlePwmPermille = static_cast<int>(value); }
        else if (key == QLatin1String("SENA")) { out.hasSpindleEna = true; out.spindleEna = static_cast<int>(value); }
        else if (key == QLatin1String("FLT")) { out.hasFaultMask = true; out.faultMask = static_cast<int>(value); }
        else if (key == QLatin1String("BF")) { out.hasFeedBase = true; out.feedBase = static_cast<int>(value); }
        else if (key == QLatin1String("EF")) { out.hasFeedEffective = true; out.feedEffective = static_cast<int>(value); }
        else if (key == QLatin1String("FOVR")) { out.hasFeedOverridePercent = true; out.feedOverridePercent = static_cast<int>(value); }
        /* unknown keys (e.g. VER) are ignored on purpose */
    }

    return true;
}

QString formatUmAsMm(qint64 um)
{
    const bool negative = (um < 0);
    const qint64 absValue = negative ? -um : um;

    const qint64 mm = absValue / 1000;
    const qint64 frac = absValue % 1000;

    QString text = QStringLiteral("%1.%2")
                       .arg(mm)
                       .arg(frac, 3, 10, QLatin1Char('0'));

    if (negative)
    {
        text.prepend(QLatin1Char('-'));
    }

    return text;
}

int effectiveSpindleRpm(int baseRpm, int percent, int minRpm, int maxRpm)
{
    int rpm = (baseRpm * percent) / 100;

    if (rpm > maxRpm)
    {
        rpm = maxRpm;
    }

    if (rpm > 0 && rpm < minRpm)
    {
        rpm = minRpm;
    }

    return rpm;
}

int jogFeedMmMin(int distanceUm, int maxFeedMmMin)
{
    if (distanceUm < 1)
    {
        distanceUm = 1;
    }

    int feedMmMin = (distanceUm * 60) / 100;

    if (feedMmMin < 1)
    {
        feedMmMin = 1;
    }

    if (feedMmMin > maxFeedMmMin)
    {
        feedMmMin = maxFeedMmMin;
    }

    return feedMmMin;
}

int adjustJogFeedForOverride(int feedMmMin, int feedOverridePercent)
{
    if (feedOverridePercent <= 0)
    {
        return feedMmMin;
    }

    int adjusted = (feedMmMin * 100 + (feedOverridePercent / 2)) / feedOverridePercent;

    if (adjusted < 1)
    {
        adjusted = 1;
    }

    return adjusted;
}

QString nextStatusPollCommand(bool streamingActive, bool refillNeeded, bool &toggleRt)
{
    if (streamingActive && refillNeeded)
    {
        return QStringLiteral("STATUS;");
    }

    const bool sendRt = toggleRt;
    toggleRt = !toggleRt;

    return sendRt ? QStringLiteral("RTSTATUS;") : QStringLiteral("STATUS;");
}

QString faultMaskToString(int faultMask)
{
    static const struct
    {
        int bit;
        const char *name;
    } kSources[] = {
        { 1 << 0, "ESTOP" },
        { 1 << 1, "ALARM_X" },
        { 1 << 2, "ALARM_Y" },
        { 1 << 3, "ALARM_Z" },
        { 1 << 4, "LIMIT_X" },
        { 1 << 5, "LIMIT_Y" },
        { 1 << 6, "LIMIT_Z" },
        { 1 << 7, "HOMING" }
    };

    QStringList names;
    for (const auto &source : kSources)
    {
        if ((faultMask & source.bit) != 0)
        {
            names.append(QString::fromLatin1(source.name));
        }
    }
    return names.join(QStringLiteral(", "));
}

QString formatSpindleHardware(bool hasSpwm, int pwmPermille, bool hasEna, int ena)
{
    QStringList parts;

    if (hasSpwm)
    {
        const double percent = static_cast<double>(pwmPermille) / 10.0;
        parts.append(QStringLiteral("PWM %1%").arg(percent, 0, 'f', 1));
    }
    if (hasEna)
    {
        parts.append(QStringLiteral("ENA %1").arg(ena));
    }

    return parts.join(QStringLiteral(" | "));
}

} // namespace cnc
