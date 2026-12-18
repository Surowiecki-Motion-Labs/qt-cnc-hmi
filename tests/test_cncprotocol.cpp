#include <QtTest/QtTest>

#include "cncprotocol.h"

class TestCncProtocol : public QObject
{
    Q_OBJECT

private slots:
    void parsesProgramStatusIdle();
    void parsesProgramStatusRunning();
    void ignoresForeignStatusLines();
    void parsesFullRtStatus();
    void parsesMinimalRtStatusAndIgnoresUnknownKeys();
    void ignoresForeignRtStatusLines();
    void formatsMicrometresAsMillimetres_data();
    void formatsMicrometresAsMillimetres();
    void computesEffectiveSpindleRpm_data();
    void computesEffectiveSpindleRpm();
    void computesJogFeed_data();
    void computesJogFeed();
    void adjustsJogFeedForOverride_data();
    void adjustsJogFeedForOverride();
    void pollCommandPrioritisesStatusDuringStreamingRefill();
    void parsesSpindleHardwareAndFaultMask();
    void formatsFaultMaskAndSpindleHardware_data();
    void formatsFaultMaskAndSpindleHardware();
};

void TestCncProtocol::parsesProgramStatusIdle()
{
    cnc::ProgramStatus st;

    QVERIFY(cnc::parseProgramStatus(QStringLiteral("STATUS:IDLE COUNT=0 INDEX=5 FREE=32"), st));
    QCOMPARE(st.state, QStringLiteral("IDLE"));
    QCOMPARE(st.count, 0);
    QCOMPARE(st.index, 5);
    QCOMPARE(st.freeSlots, 32);
}

void TestCncProtocol::parsesProgramStatusRunning()
{
    cnc::ProgramStatus st;

    QVERIFY(cnc::parseProgramStatus(QStringLiteral("STATUS:RUNNING COUNT=12 INDEX=3"), st));
    QCOMPARE(st.state, QStringLiteral("RUNNING"));
    QCOMPARE(st.count, 12);
    QCOMPARE(st.index, 3);
    QCOMPARE(st.freeSlots, -1);

    QVERIFY(cnc::parseProgramStatus(QStringLiteral("STATUS:ERROR"), st));
    QCOMPARE(st.state, QStringLiteral("ERROR"));
    QCOMPARE(st.count, -1);
}

void TestCncProtocol::ignoresForeignStatusLines()
{
    cnc::ProgramStatus st;

    QVERIFY(!cnc::parseProgramStatus(QStringLiteral("RTSTATUS:XU=0"), st));
    QVERIFY(!cnc::parseProgramStatus(QStringLiteral("OK:RUN"), st));
    QVERIFY(!cnc::parseProgramStatus(QStringLiteral("STATUS:"), st));
}

void TestCncProtocol::parsesFullRtStatus()
{
    const QString line = QStringLiteral(
        "RTSTATUS:X=12800;Y=-6400;Z=0;"
        "XU=10000;YU=-5000;ZU=250;"
        "TX=12800;TY=0;TZ=0;TXU=10000;TYU=0;TZU=0;"
        "RXR=0;RYR=0;RZR=0;RXRU=0;RYRU=0;RZRU=0;"
        "BF=21333;EF=10667;FOVR=50;"
        "SPON=1;SBRPM=12000;SERPM=6000;SOVR=50;SDIR=1;"
        "BUSY=1;ALARM=0;ESTOP=0;HX=1;HY=0;HZ=1;ALL=0;VER=1.1.0");

    cnc::RtStatus st;
    QVERIFY(cnc::parseRtStatus(line, st));

    QCOMPARE(st.xUm, qint64(10000));
    QCOMPARE(st.yUm, qint64(-5000));
    QCOMPARE(st.zUm, qint64(250));
    QCOMPARE(st.busy, 1);
    QCOMPARE(st.alarm, 0);
    QCOMPARE(st.estop, 0);
    QCOMPARE(st.homedX, 1);
    QCOMPARE(st.homedY, 0);
    QCOMPARE(st.homedZ, 1);
    QCOMPARE(st.allHomed, 0);

    QVERIFY(st.hasSpindleOn);
    QCOMPARE(st.spindleOn, 1);
    QVERIFY(st.hasSpindleBaseRpm);
    QCOMPARE(st.spindleBaseRpm, 12000);
    QVERIFY(st.hasSpindleEffectiveRpm);
    QCOMPARE(st.spindleEffectiveRpm, 6000);
    QVERIFY(st.hasSpindleOverridePercent);
    QCOMPARE(st.spindleOverridePercent, 50);
    QVERIFY(st.hasSpindleDirCw);
    QCOMPARE(st.spindleDirCw, 1);

    QVERIFY(st.hasFeedBase);
    QCOMPARE(st.feedBase, 21333);
    QVERIFY(st.hasFeedEffective);
    QCOMPARE(st.feedEffective, 10667);
    QVERIFY(st.hasFeedOverridePercent);
    QCOMPARE(st.feedOverridePercent, 50);
}

void TestCncProtocol::parsesMinimalRtStatusAndIgnoresUnknownKeys()
{
    cnc::RtStatus st;

    QVERIFY(cnc::parseRtStatus(QStringLiteral("RTSTATUS:XU=-1234;BUSY=0;FUTURE=abc;VER=1.1.0"), st));
    QCOMPARE(st.xUm, qint64(-1234));
    QCOMPARE(st.busy, 0);
    QVERIFY(!st.hasFeedOverridePercent);
    QVERIFY(!st.hasSpindleOn);
    QCOMPARE(st.alarm, 0);
}

void TestCncProtocol::ignoresForeignRtStatusLines()
{
    cnc::RtStatus st;

    QVERIFY(!cnc::parseRtStatus(QStringLiteral("STATUS:IDLE"), st));
    QVERIFY(!cnc::parseRtStatus(QStringLiteral("OK:GC"), st));
}

void TestCncProtocol::formatsMicrometresAsMillimetres_data()
{
    QTest::addColumn<qint64>("um");
    QTest::addColumn<QString>("expected");

    QTest::newRow("zero") << qint64(0) << QStringLiteral("0.000");
    QTest::newRow("positive") << qint64(12345) << QStringLiteral("12.345");
    QTest::newRow("one mm") << qint64(1000) << QStringLiteral("1.000");
    QTest::newRow("negative") << qint64(-500) << QStringLiteral("-0.500");
    QTest::newRow("negative large") << qint64(-12345) << QStringLiteral("-12.345");
    QTest::newRow("one um") << qint64(1) << QStringLiteral("0.001");
}

void TestCncProtocol::formatsMicrometresAsMillimetres()
{
    QFETCH(qint64, um);
    QFETCH(QString, expected);

    QCOMPARE(cnc::formatUmAsMm(um), expected);
}

void TestCncProtocol::computesEffectiveSpindleRpm_data()
{
    QTest::addColumn<int>("base");
    QTest::addColumn<int>("percent");
    QTest::addColumn<int>("min");
    QTest::addColumn<int>("max");
    QTest::addColumn<int>("expected");

    QTest::newRow("100%") << 12000 << 100 << 1000 << 24000 << 12000;
    QTest::newRow("50%") << 12000 << 50 << 1000 << 24000 << 6000;
    QTest::newRow("150%") << 12000 << 150 << 1000 << 24000 << 18000;
    QTest::newRow("clamp max") << 20000 << 150 << 1000 << 24000 << 24000;
    QTest::newRow("clamp min") << 1000 << 50 << 1000 << 24000 << 1000;
    QTest::newRow("zero base") << 0 << 100 << 1000 << 24000 << 0;
}

void TestCncProtocol::computesEffectiveSpindleRpm()
{
    QFETCH(int, base);
    QFETCH(int, percent);
    QFETCH(int, min);
    QFETCH(int, max);
    QFETCH(int, expected);

    QCOMPARE(cnc::effectiveSpindleRpm(base, percent, min, max), expected);
}

void TestCncProtocol::computesJogFeed_data()
{
    QTest::addColumn<int>("distanceUm");
    QTest::addColumn<int>("maxFeed");
    QTest::addColumn<int>("expected");

    QTest::newRow("1 mm cap") << 1000 << 100 << 100;
    QTest::newRow("100 um") << 100 << 100 << 60;
    QTest::newRow("10 um") << 10 << 100 << 6;
    QTest::newRow("1 um min feed") << 1 << 100 << 1;
    QTest::newRow("zero distance") << 0 << 100 << 1;
    QTest::newRow("10 mm cap") << 10000 << 100 << 100;
    QTest::newRow("higher cap") << 1000 << 1000 << 600;
}

void TestCncProtocol::computesJogFeed()
{
    QFETCH(int, distanceUm);
    QFETCH(int, maxFeed);
    QFETCH(int, expected);

    QCOMPARE(cnc::jogFeedMmMin(distanceUm, maxFeed), expected);
}

void TestCncProtocol::adjustsJogFeedForOverride_data()
{
    QTest::addColumn<int>("feed");
    QTest::addColumn<int>("override");
    QTest::addColumn<int>("expected");

    QTest::newRow("100%") << 6 << 100 << 6;
    QTest::newRow("50% doubles") << 6 << 50 << 12;
    QTest::newRow("150%") << 6 << 150 << 4;
    QTest::newRow("min 1") << 1 << 150 << 1;
    QTest::newRow("zero override keeps feed") << 6 << 0 << 6;
}

void TestCncProtocol::adjustsJogFeedForOverride()
{
    QFETCH(int, feed);
    QFETCH(int, override);
    QFETCH(int, expected);

    QCOMPARE(cnc::adjustJogFeedForOverride(feed, override), expected);
}

void TestCncProtocol::pollCommandPrioritisesStatusDuringStreamingRefill()
{
    bool toggle = false;

    /* while streaming needs refill: always STATUS, RTSTATUS never chosen */
    for (int i = 0; i < 6; ++i)
    {
        QCOMPARE(cnc::nextStatusPollCommand(true, true, toggle), QStringLiteral("STATUS;"));
    }
    QVERIFY(!toggle);

    /* streaming with all lines already sent: alternates so RTSTATUS still updates */
    QCOMPARE(cnc::nextStatusPollCommand(true, false, toggle), QStringLiteral("STATUS;"));
    QCOMPARE(cnc::nextStatusPollCommand(true, false, toggle), QStringLiteral("RTSTATUS;"));
    QCOMPARE(cnc::nextStatusPollCommand(true, false, toggle), QStringLiteral("STATUS;"));

    /* idle: original alternating order STATUS -> RTSTATUS -> STATUS */
    bool idleToggle = false;
    QCOMPARE(cnc::nextStatusPollCommand(false, false, idleToggle), QStringLiteral("STATUS;"));
    QCOMPARE(cnc::nextStatusPollCommand(false, false, idleToggle), QStringLiteral("RTSTATUS;"));
    QCOMPARE(cnc::nextStatusPollCommand(false, false, idleToggle), QStringLiteral("STATUS;"));
}

void TestCncProtocol::parsesSpindleHardwareAndFaultMask()
{
    cnc::RtStatus st;

    const QString line = QStringLiteral(
        "RTSTATUS:SPON=1;SBRPM=12000;SERPM=6000;SOVR=50;SDIR=1;"
        "SPWM=300;SENA=1;BUSY=0;ALARM=1;ESTOP=0;FLT=20;VER=1.4.0");
    QVERIFY(cnc::parseRtStatus(line, st));

    QVERIFY(st.hasSpindlePwm);
    QCOMPARE(st.spindlePwmPermille, 300);
    QVERIFY(st.hasSpindleEna);
    QCOMPARE(st.spindleEna, 1);
    QVERIFY(st.hasFaultMask);
    QCOMPARE(st.faultMask, 20);

    /* old firmware without the new fields: flags stay false */
    QVERIFY(cnc::parseRtStatus(QStringLiteral("RTSTATUS:SPON=0;BUSY=0;ALARM=0;ESTOP=0"), st));
    QVERIFY(!st.hasSpindlePwm);
    QVERIFY(!st.hasSpindleEna);
    QVERIFY(!st.hasFaultMask);
}

void TestCncProtocol::formatsFaultMaskAndSpindleHardware_data()
{
    QTest::addColumn<int>("mask");
    QTest::addColumn<QString>("expected");

    QTest::newRow("none") << 0 << QString();
    QTest::newRow("estop") << 1 << QStringLiteral("ESTOP");
    QTest::newRow("alarm X") << 2 << QStringLiteral("ALARM_X");
    QTest::newRow("alarm Y") << 4 << QStringLiteral("ALARM_Y");
    QTest::newRow("alarm Z") << 8 << QStringLiteral("ALARM_Z");
    QTest::newRow("limit X") << 16 << QStringLiteral("LIMIT_X");
    QTest::newRow("limit Y") << 32 << QStringLiteral("LIMIT_Y");
    QTest::newRow("limit Z") << 64 << QStringLiteral("LIMIT_Z");
    QTest::newRow("homing") << 128 << QStringLiteral("HOMING");
    QTest::newRow("combined") << 17 << QStringLiteral("ESTOP, LIMIT_X");
    QTest::newRow("combined alarm+limit") << 36 << QStringLiteral("ALARM_Y, LIMIT_Y");
    QTest::newRow("all") << 255
                         << QStringLiteral("ESTOP, ALARM_X, ALARM_Y, ALARM_Z, LIMIT_X, LIMIT_Y, LIMIT_Z, HOMING");
}

void TestCncProtocol::formatsFaultMaskAndSpindleHardware()
{
    QFETCH(int, mask);
    QFETCH(QString, expected);

    QCOMPARE(cnc::faultMaskToString(mask), expected);

    QCOMPARE(cnc::formatSpindleHardware(false, 0, false, 0), QString());
    QCOMPARE(cnc::formatSpindleHardware(true, 300, true, 1), QStringLiteral("PWM 30.0% | ENA 1"));
    QCOMPARE(cnc::formatSpindleHardware(true, 1000, false, 0), QStringLiteral("PWM 100.0%"));
    QCOMPARE(cnc::formatSpindleHardware(false, 0, true, 0), QStringLiteral("ENA 0"));
}

QTEST_APPLESS_MAIN(TestCncProtocol)
#include "test_cncprotocol.moc"
