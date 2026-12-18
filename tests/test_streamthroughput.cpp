#include <QtTest/QtTest>

#include <QQueue>

#include "programstreamer.h"
#include "cncprotocol.h"

/*
 * Deterministic virtual transport benchmark: drives the real ProgramStreamer
 * with a virtual clock, a virtual CommandScheduler (2 ms between commands),
 * 25 ms STATUS polling while streaming and a firmware model with a 32-line
 * program buffer and 5 ms execution time per line (0.05 mm @ F600 in the
 * simulator). Measures end-to-end lines/s and checks no ADD is rejected.
 */

struct ScheduledItem
{
    QString line;
    int delayAfterMs = 0;
};

class VirtualFirmware
{
public:
    static constexpr int kBufferCapacity = 32;
    static constexpr qint64 kLineDurationUs = 5000;
    static constexpr qint64 kPollIntervalUs = 25000; // streaming STATUS interval

    int count = 0;
    int executed = 0;
    bool running = false;
    QString state = QStringLiteral("IDLE");
    qint64 lineDoneAtUs = -1;
    int overflowErrors = 0;
    bool rtStatusSeenWhileRefillNeeded = false;

    QStringList handleCommand(const QString &line, qint64 nowUs)
    {
        QStringList responses;

        if (line == QStringLiteral("CLEAR;"))
        {
            count = 0;
            executed = 0;
            running = false;
            state = QStringLiteral("IDLE");
            lineDoneAtUs = -1;
            responses.append(QStringLiteral("OK:CLEAR"));
        }
        else if (line.startsWith(QStringLiteral("ADD:")))
        {
            if (count >= kBufferCapacity)
            {
                overflowErrors++;
                responses.append(QStringLiteral("ERR:FULL [%1]").arg(line.mid(4)));
            }
            else
            {
                count++;
                responses.append(QStringLiteral("OK:ADD [%1]").arg(line.mid(4)));
            }
        }
        else if (line == QStringLiteral("RUN;"))
        {
            if (state == QStringLiteral("IDLE") && count > 0)
            {
                state = QStringLiteral("RUNNING");
                running = true;
                if (lineDoneAtUs < 0)
                {
                    lineDoneAtUs = nowUs + kLineDurationUs;
                }
                responses.append(QStringLiteral("OK:RUN"));
            }
            else
            {
                responses.append(QStringLiteral("ERR:STATE [RUN;]"));
            }
        }
        else if (line == QStringLiteral("STATUS;"))
        {
            responses.append(QStringLiteral("STATUS:%1 COUNT=%2 INDEX=%3 FREE=%4")
                                 .arg(state)
                                 .arg(count)
                                 .arg(executed)
                                 .arg(kBufferCapacity - count));
        }
        else if (line == QStringLiteral("RTSTATUS;"))
        {
            responses.append(QStringLiteral("RTSTATUS:XU=0;BUSY=%1;ALARM=0;ESTOP=0")
                                 .arg(running ? 1 : 0));
        }
        else if (line.startsWith(QStringLiteral("FOVR:")) || line.startsWith(QStringLiteral("SOVR:")))
        {
            responses.append(QStringLiteral("OK"));
        }

        return responses;
    }

    void advanceTo(qint64 nowUs)
    {
        while (running && count > 0 && lineDoneAtUs >= 0 && lineDoneAtUs <= nowUs)
        {
            count--;
            executed++;
            if (count == 0)
            {
                running = false;
                state = QStringLiteral("IDLE");
                lineDoneAtUs = -1;
            }
            else
            {
                lineDoneAtUs += kLineDurationUs;
            }
        }
    }

    qint64 nextLineDoneUs() const
    {
        return (running && count > 0 && lineDoneAtUs >= 0) ? lineDoneAtUs : -1;
    }
};

class TestStreamThroughput : public QObject
{
    Q_OBJECT

private slots:
    void virtualTransportStreamsOver100LinesPerSecond();
};

void TestStreamThroughput::virtualTransportStreamsOver100LinesPerSecond()
{
    const int totalLines = 300;

    QStringList lines;
    for (int i = 0; i < totalLines; ++i)
    {
        lines.append(QStringLiteral("G1 X50 F600;"));
    }

    ProgramStreamer streamer;
    streamer.configure(32, 32, 32, 1, 2);
    streamer.setProgram(lines);

    VirtualFirmware firmware;
    QQueue<ScheduledItem> schedQueue;
    qint64 schedDueUs = -1;
    qint64 nowUs = 0;
    qint64 pollDueUs = -1;
    bool sendRtToggle = false;
    int finishedCount = 0;
    QStringList errorLogs;

    auto wakeScheduler = [&]() {
        if (!schedQueue.isEmpty() && schedDueUs < 0)
        {
            schedDueUs = nowUs;
        }
    };

    auto deliver = [&](const QStringList &responses) {
        for (const QString &resp : responses)
        {
            streamer.handleResponseLine(resp);
            cnc::ProgramStatus st;
            if (cnc::parseProgramStatus(resp, st))
            {
                streamer.handleStatus(st);
            }
        }
        wakeScheduler();
    };

    QObject::connect(&streamer, &ProgramStreamer::commandReady,
                     [&](const QString &line, int delayAfterMs) {
                         ScheduledItem item;
                         item.line = line;
                         item.delayAfterMs = delayAfterMs;
                         schedQueue.enqueue(item);
                         wakeScheduler();
                     });
    QObject::connect(&streamer, &ProgramStreamer::finished,
                     [&]() { finishedCount++; });
    QObject::connect(&streamer, &ProgramStreamer::logMessage,
                     [&](const QString &msg) {
                         if (msg.contains(QStringLiteral("Błąd")))
                         {
                             errorLogs.append(msg);
                         }
                     });
    QObject::connect(&streamer, &ProgramStreamer::streamingChanged,
                     [&](bool active) {
                         if (active)
                         {
                             pollDueUs = nowUs + VirtualFirmware::kPollIntervalUs;
                         }
                     });

    /* user clicks Send Program, then immediately Run */
    streamer.uploadProgram();
    streamer.beginRun();

    const qint64 guardEndUs = 30LL * 1000 * 1000;
    while (finishedCount == 0 && nowUs < guardEndUs)
    {
        qint64 nextEvent = -1;

        auto consider = [&](qint64 t) {
            if (t >= 0 && (nextEvent < 0 || t < nextEvent))
            {
                nextEvent = t;
            }
        };

        if (!schedQueue.isEmpty() && schedDueUs >= 0)
        {
            consider(schedDueUs);
        }
        if (pollDueUs >= 0)
        {
            consider(pollDueUs);
        }
        consider(firmware.nextLineDoneUs());

        if (nextEvent < 0)
        {
            break;
        }

        if (nextEvent < nowUs)
        {
            nextEvent = nowUs;
        }
        nowUs = nextEvent;
        firmware.advanceTo(nowUs);

        /* scheduled command due */
        if (!schedQueue.isEmpty() && schedDueUs >= 0 && schedDueUs <= nowUs)
        {
            const ScheduledItem item = schedQueue.dequeue();
            schedDueUs = -1;

            const QStringList responses = firmware.handleCommand(item.line, nowUs);
            if (!schedQueue.isEmpty())
            {
                schedDueUs = nowUs + static_cast<qint64>(item.delayAfterMs) * 1000LL;
            }
            deliver(responses);
        }

        /* status poll due */
        if (pollDueUs >= 0 && pollDueUs <= nowUs)
        {
            pollDueUs += VirtualFirmware::kPollIntervalUs;

            if (schedQueue.isEmpty())
            {
                const bool streaming = streamer.isStreaming();
                const bool refill = streamer.needsRefill();
                const QString cmd = cnc::nextStatusPollCommand(streaming, refill, sendRtToggle);
                if (streaming && refill && cmd != QStringLiteral("STATUS;"))
                {
                    firmware.rtStatusSeenWhileRefillNeeded = true;
                }
                const QStringList responses = firmware.handleCommand(cmd, nowUs);
                deliver(responses);
            }
        }
    }

    const double durationSeconds = static_cast<double>(nowUs) / 1000000.0;
    const double linesPerSecond = (durationSeconds > 0.0)
                                      ? (static_cast<double>(totalLines) / durationSeconds)
                                      : 0.0;

    qInfo("virtual streaming: %d lines in %.3f s => %.1f lines/s",
          totalLines, durationSeconds, linesPerSecond);

    QCOMPARE(finishedCount, 1);
    QVERIFY(streamer.isFinished());
    QVERIFY(!streamer.isStreaming());
    QCOMPARE(firmware.overflowErrors, 0);
    QVERIFY(errorLogs.isEmpty());
    QCOMPARE(firmware.executed, totalLines);
    QCOMPARE(firmware.count, 0);
    QVERIFY(!firmware.rtStatusSeenWhileRefillNeeded);
    QVERIFY2(linesPerSecond >= 100.0,
             qPrintable(QStringLiteral("streaming too slow: %1 lines/s").arg(linesPerSecond)));
}

QTEST_GUILESS_MAIN(TestStreamThroughput)
#include "test_streamthroughput.moc"
