#include <QtTest/QtTest>

#include <QElapsedTimer>
#include <QFileInfo>
#include <QProcess>
#include <QQueue>

#include "programstreamer.h"
#include "cncprotocol.h"

/*
 * Optional end-to-end HMI -> real firmware simulator measurement.
 * Set CNC_SIM_EXE to the cnc-sim executable (e.g. cnc-firmware-simulator/build/cnc-sim.exe).
 * The test drives the real ProgramStreamer through a virtual scheduler and polls
 * STATUS while the simulator executes 300 motion lines (0.05 mm @ F600).
 */
class SimulatorCli
{
public:
    bool start(const QString &exe)
    {
        m_process.start(exe, QStringList());
        if (!m_process.waitForStarted(5000))
        {
            return false;
        }
        m_process.waitForReadyRead(100);
        m_buffer += m_process.readAllStandardOutput();
        return true;
    }

    ~SimulatorCli()
    {
        m_process.kill();
        m_process.waitForFinished(1000);
    }

    QByteArray exchange(const QString &line, bool expectAdvanceMarker)
    {
        QByteArray response;
        m_process.write(line.toUtf8());
        m_process.write("\n");
        m_process.waitForBytesWritten(5000);

        QElapsedTimer timer;
        timer.start();
        bool gotAdvance = false;

        while (timer.elapsed() < 5000)
        {
            while (true)
            {
                const int idx = m_buffer.indexOf('\n');
                if (idx < 0)
                {
                    break;
                }
                const QByteArray raw = m_buffer.left(idx);
                m_buffer.remove(0, idx + 1);
                const QString text = QString::fromUtf8(raw).trimmed();
                if (text.isEmpty())
                {
                    continue;
                }
                if (text.startsWith(QStringLiteral("[sim] advanced")))
                {
                    gotAdvance = true;
                    continue;
                }
                if (text.startsWith(QStringLiteral("[sim]")))
                {
                    continue;
                }
                if (!expectAdvanceMarker)
                {
                    response = raw;
                    return response;
                }
            }

            if (expectAdvanceMarker && gotAdvance)
            {
                return QByteArray();
            }

            m_process.waitForReadyRead(20);
            m_buffer += m_process.readAllStandardOutput();
        }

        return response;
    }

private:
    QProcess m_process;
    QByteArray m_buffer;
};

struct ScheduledItem
{
    QString line;
    int delayAfterMs = 0;
};

class TestSimStreaming : public QObject
{
    Q_OBJECT

private slots:
    void realSimulatorStreamsOver100LinesPerSecond();
};

void TestSimStreaming::realSimulatorStreamsOver100LinesPerSecond()
{
    const QString exe = qEnvironmentVariable("CNC_SIM_EXE");
    if (exe.isEmpty() || !QFileInfo::exists(exe))
    {
        QSKIP("CNC_SIM_EXE not set; skipping real simulator streaming measurement");
    }

    SimulatorCli sim;
    QVERIFY2(sim.start(exe), "failed to start cnc-sim");

    const int motionLines = 300;
    QStringList lines;
    lines.append(QStringLiteral("G91;"));
    for (int i = 0; i < motionLines; ++i)
    {
        lines.append(QStringLiteral("G1 X50 F600;"));
    }
    const int totalLines = lines.size();

    ProgramStreamer streamer;
    streamer.configure(32, 32, 32, 1, 2);
    streamer.setProgram(lines);

    QQueue<ScheduledItem> schedQueue;
    qint64 schedDueUs = -1;
    qint64 pollDueUs = -1;
    qint64 simTimeUs = 0;
    bool sendRtToggle = false;
    int finishedCount = 0;
    QStringList errorLogs;
    cnc::ProgramStatus lastStatus;

    auto wakeScheduler = [&]() {
        if (!schedQueue.isEmpty() && schedDueUs < 0)
        {
            schedDueUs = simTimeUs;
        }
    };

    auto deliver = [&](const QByteArray &response) {
        if (response.isEmpty())
        {
            return;
        }
        const QString text = QString::fromUtf8(response).trimmed();
        if (text.startsWith(QStringLiteral("ERR:")))
        {
            errorLogs.append(text);
        }
        streamer.handleResponseLine(text);
        cnc::ProgramStatus st;
        if (cnc::parseProgramStatus(text, st))
        {
            lastStatus = st;
            streamer.handleStatus(st);
        }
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
                             pollDueUs = simTimeUs + 25000;
                         }
                     });

    streamer.uploadProgram();
    streamer.beginRun();

    const qint64 guardUs = 20LL * 1000 * 1000;
    while (finishedCount == 0 && simTimeUs < guardUs)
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
        if (nextEvent < 0)
        {
            break;
        }

        if (nextEvent > simTimeUs)
        {
            const qint64 deltaUs = nextEvent - simTimeUs;
            const int deltaMs = static_cast<int>((deltaUs + 999) / 1000);
            sim.exchange(QStringLiteral("@advance %1").arg(deltaMs), true);
            simTimeUs += static_cast<qint64>(deltaMs) * 1000LL;
        }

        if (!schedQueue.isEmpty() && schedDueUs >= 0 && schedDueUs <= simTimeUs)
        {
            const ScheduledItem item = schedQueue.dequeue();
            const qint64 sendTimeUs = simTimeUs;
            schedDueUs = -1;

            const QByteArray response = sim.exchange(item.line, false);
            simTimeUs += 2000; /* cnc-sim advances 2 ms per protocol command */
            if (!schedQueue.isEmpty())
            {
                schedDueUs = sendTimeUs + static_cast<qint64>(item.delayAfterMs) * 1000LL;
            }
            deliver(response);
            wakeScheduler();
        }

        if (pollDueUs >= 0 && pollDueUs <= simTimeUs)
        {
            pollDueUs += 25000;
            if (schedQueue.isEmpty())
            {
                const QString cmd = cnc::nextStatusPollCommand(streamer.isStreaming(),
                                                               streamer.needsRefill(),
                                                               sendRtToggle);
                const QByteArray response = sim.exchange(cmd, false);
                simTimeUs += 2000;
                deliver(response);
                wakeScheduler();
            }
        }
    }

    const double durationSeconds = static_cast<double>(simTimeUs) / 1000000.0;
    const double linesPerSecond = (durationSeconds > 0.0)
                                      ? (static_cast<double>(totalLines) / durationSeconds)
                                      : 0.0;

    qInfo("real simulator streaming: %d lines in %.3f s => %.1f lines/s",
          totalLines, durationSeconds, linesPerSecond);

    QCOMPARE(finishedCount, 1);
    QVERIFY(streamer.isFinished());
    QVERIFY2(errorLogs.isEmpty(), qPrintable(errorLogs.join(QStringLiteral(" | "))));
    QCOMPARE(lastStatus.index, totalLines);
    QCOMPARE(lastStatus.state, QStringLiteral("IDLE"));
    QVERIFY2(linesPerSecond >= 100.0,
             qPrintable(QStringLiteral("HMI->simulator streaming too slow: %1 lines/s")
                            .arg(linesPerSecond)));
}

QTEST_GUILESS_MAIN(TestSimStreaming)
#include "test_sim_streaming.moc"
