#include <QtTest/QtTest>

#include "programstreamer.h"
#include "cncprotocol.h"

struct EmittedCommand
{
    QString line;
    int delayAfterMs = 0;
};

static QStringList makeLines(int count)
{
    QStringList lines;
    for (int i = 0; i < count; ++i)
    {
        lines.append(QStringLiteral("G1 X%1 F600;").arg(i + 1));
    }
    return lines;
}

class TestProgramStreamer : public QObject
{
    Q_OBJECT

private:
    static QList<EmittedCommand> attach(ProgramStreamer &streamer,
                                        QSignalSpy &finished,
                                        QSignalSpy &streamingChanged)
    {
        QList<EmittedCommand> commands;
        QObject::connect(&streamer, &ProgramStreamer::commandReady,
                         [&commands](const QString &line, int delayAfterMs) {
                             EmittedCommand c;
                             c.line = line;
                             c.delayAfterMs = delayAfterMs;
                             commands.append(c);
                         });
        Q_UNUSED(finished);
        Q_UNUSED(streamingChanged);
        return commands;
    }

private slots:
    void defaultConfigMatchesStreamingTargets();
    void uploadEmitsClearAndInitialChunk();
    void refillUsesFreeSlotsMinusPendingAdds();
    void refillRespectsChunkSizeAndThreshold();
    void idleWhileRemainingLinesResumesWithRunAfterAdds();
    void staleIdleBeforeRunDoesNotFinishOrDuplicateRun();
    void finishOnlyAfterAllLinesAndRunObserved();
    void abortStopsStreamingAndClearsPending();
    void addErrorStopsStreaming();
};

void TestProgramStreamer::defaultConfigMatchesStreamingTargets()
{
    ProgramStreamer streamer;

    QCOMPARE(streamer.bufferCapacity(), 32);
    QCOMPARE(streamer.initialChunkSize(), 32);
    QCOMPARE(streamer.refillChunkSize(), 32);
    QCOMPARE(streamer.refillThreshold(), 1);
    QCOMPARE(streamer.addDelayMs(), 2);
    QVERIFY(!streamer.isStreaming());
    QVERIFY(!streamer.isFinished());
    QVERIFY(!streamer.hasProgram());
}

void TestProgramStreamer::uploadEmitsClearAndInitialChunk()
{
    ProgramStreamer streamer;
    streamer.setProgram(makeLines(100));
    QSignalSpy finished(&streamer, &ProgramStreamer::finished);
    QSignalSpy streamingChanged(&streamer, &ProgramStreamer::streamingChanged);
    const QList<EmittedCommand> commands = attach(streamer, finished, streamingChanged);

    streamer.uploadProgram();

    QCOMPARE(commands.size(), 33); /* CLEAR + 32 ADDs */
    QCOMPARE(commands.at(0).line, QStringLiteral("CLEAR;"));
    QCOMPARE(commands.at(0).delayAfterMs, 10);
    for (int i = 1; i < 33; ++i)
    {
        QCOMPARE(commands.at(i).line, "ADD:" + QStringLiteral("G1 X%1 F600;").arg(i));
        QCOMPARE(commands.at(i).delayAfterMs, 2);
    }

    QCOMPARE(streamer.nextLineIndex(), 32);
    QCOMPARE(streamer.pendingAdds(), 32);
    QVERIFY(!streamer.isStreaming());
    QVERIFY(streamer.hasProgram());
    QCOMPARE(streamer.totalLines(), 100);
}

void TestProgramStreamer::refillUsesFreeSlotsMinusPendingAdds()
{
    ProgramStreamer streamer;
    streamer.setProgram(makeLines(100));
    QSignalSpy finished(&streamer, &ProgramStreamer::finished);
    QSignalSpy streamingChanged(&streamer, &ProgramStreamer::streamingChanged);
    QList<EmittedCommand> commands = attach(streamer, finished, streamingChanged);

    streamer.uploadProgram();
    commands.clear();

    /* initial 32 ADDs acknowledged by firmware -> pending 0 */
    for (int i = 0; i < 32; ++i)
    {
        streamer.handleResponseLine(QStringLiteral("OK:ADD [G1 X1 F600;]"));
    }
    QCOMPARE(streamer.pendingAdds(), 0);

    streamer.beginRun();
    QCOMPARE(commands.size(), 1);
    QCOMPARE(commands.at(0).line, QStringLiteral("RUN;"));
    QVERIFY(streamer.isStreaming());
    streamer.handleResponseLine(QStringLiteral("OK:RUN"));
    commands.clear();

    cnc::ProgramStatus running;
    running.state = QStringLiteral("RUNNING");
    running.count = 32;
    running.index = 0;
    running.freeSlots = 0;
    streamer.handleStatus(running);
    QCOMPARE(commands.size(), 0); /* buffer full */

    /* 12 slots freed: refill all 12 immediately on this STATUS */
    running.count = 20;
    running.index = 12;
    running.freeSlots = 12;
    streamer.handleStatus(running);
    QCOMPARE(commands.size(), 12);
    QCOMPARE(streamer.nextLineIndex(), 44);
    QCOMPARE(streamer.pendingAdds(), 12);
    QCOMPARE(commands.first().line, QStringLiteral("ADD:G1 X33 F600;"));
    QCOMPARE(commands.last().line, QStringLiteral("ADD:G1 X44 F600;"));
    QCOMPARE(commands.first().delayAfterMs, 2);

    /* stale STATUS before the 12 OK:ADD responses must not overfill */
    commands.clear();
    streamer.handleStatus(running);
    QCOMPARE(commands.size(), 0);
    QCOMPARE(streamer.nextLineIndex(), 44);

    for (int i = 0; i < 12; ++i)
    {
        streamer.handleResponseLine(QStringLiteral("OK:ADD [G1 X33 F600;]"));
    }
    QCOMPARE(streamer.pendingAdds(), 0);

    running.count = 12;
    running.index = 32;
    running.freeSlots = 20;
    streamer.handleStatus(running);
    QCOMPARE(commands.size(), 20); /* fills all free slots */
    QCOMPARE(streamer.nextLineIndex(), 64);
}

void TestProgramStreamer::refillRespectsChunkSizeAndThreshold()
{
    ProgramStreamer streamer;
    streamer.configure(32, 8, 4, 6, 2);
    streamer.setProgram(makeLines(50));
    QSignalSpy finished(&streamer, &ProgramStreamer::finished);
    QSignalSpy streamingChanged(&streamer, &ProgramStreamer::streamingChanged);
    QList<EmittedCommand> commands = attach(streamer, finished, streamingChanged);

    streamer.uploadProgram();
    QCOMPARE(commands.size(), 9); /* CLEAR + 8 initial */
    QCOMPARE(streamer.nextLineIndex(), 8);
    for (int i = 0; i < 8; ++i)
    {
        streamer.handleResponseLine(QStringLiteral("OK:ADD [x]"));
    }
    commands.clear();
    streamer.beginRun();
    streamer.handleResponseLine(QStringLiteral("OK:RUN"));
    commands.clear();

    cnc::ProgramStatus running;
    running.state = QStringLiteral("RUNNING");
    running.count = 32;
    running.freeSlots = 5; /* below threshold 6 */
    streamer.handleStatus(running);
    QCOMPARE(commands.size(), 0);

    running.freeSlots = 10;
    streamer.handleStatus(running);
    QCOMPARE(commands.size(), 4); /* capped by refill chunk size */
    QCOMPARE(streamer.pendingAdds(), 4);
}

void TestProgramStreamer::idleWhileRemainingLinesResumesWithRunAfterAdds()
{
    ProgramStreamer streamer;
    streamer.setProgram(makeLines(40));
    QSignalSpy finished(&streamer, &ProgramStreamer::finished);
    QSignalSpy streamingChanged(&streamer, &ProgramStreamer::streamingChanged);
    QList<EmittedCommand> commands = attach(streamer, finished, streamingChanged);

    streamer.uploadProgram();
    for (int i = 0; i < 32; ++i)
    {
        streamer.handleResponseLine(QStringLiteral("OK:ADD [x]"));
    }
    commands.clear();
    streamer.beginRun();
    streamer.handleResponseLine(QStringLiteral("OK:RUN"));
    commands.clear();

    cnc::ProgramStatus idle;
    idle.state = QStringLiteral("IDLE");
    idle.count = 0;
    idle.index = 32;
    idle.freeSlots = 32;
    streamer.handleStatus(idle);

    QCOMPARE(commands.size(), 9); /* 8 remaining ADDs + RUN */
    QCOMPARE(commands.at(0).line, QStringLiteral("ADD:G1 X33 F600;"));
    QCOMPARE(commands.at(7).line, QStringLiteral("ADD:G1 X40 F600;"));
    QCOMPARE(commands.at(8).line, QStringLiteral("RUN;"));
    QCOMPARE(streamer.nextLineIndex(), 40);
    QCOMPARE(streamer.pendingAdds(), 8);
    QVERIFY(streamer.isStreaming());

    for (int i = 0; i < 8; ++i)
    {
        streamer.handleResponseLine(QStringLiteral("OK:ADD [x]"));
    }
    streamer.handleResponseLine(QStringLiteral("OK:RUN"));
    commands.clear();

    cnc::ProgramStatus running;
    running.state = QStringLiteral("RUNNING");
    running.freeSlots = 0;
    streamer.handleStatus(running);

    cnc::ProgramStatus done;
    done.state = QStringLiteral("IDLE");
    done.count = 0;
    done.index = 40;
    done.freeSlots = 32;
    streamer.handleStatus(done);

    QVERIFY(streamer.isFinished());
    QVERIFY(!streamer.isStreaming());
    QCOMPARE(finished.count(), 1);
    QVERIFY(streamingChanged.count() >= 2);
}

void TestProgramStreamer::staleIdleBeforeRunDoesNotFinishOrDuplicateRun()
{
    ProgramStreamer streamer;
    streamer.setProgram(makeLines(32));
    QSignalSpy finished(&streamer, &ProgramStreamer::finished);
    QSignalSpy streamingChanged(&streamer, &ProgramStreamer::streamingChanged);
    const QList<EmittedCommand> commands = attach(streamer, finished, streamingChanged);

    streamer.uploadProgram();
    for (int i = 0; i < 32; ++i)
    {
        streamer.handleResponseLine(QStringLiteral("OK:ADD [x]"));
    }
    streamer.beginRun();

    /* STATUS response from before RUN was processed: IDLE with buffered lines */
    cnc::ProgramStatus stale;
    stale.state = QStringLiteral("IDLE");
    stale.count = 32;
    stale.index = 0;
    stale.freeSlots = 0;
    streamer.handleStatus(stale);

    QVERIFY(!streamer.isFinished());
    QVERIFY(streamer.isStreaming());
    int runCount = 0;
    for (const EmittedCommand &c : commands)
    {
        if (c.line == QStringLiteral("RUN;"))
        {
            ++runCount;
        }
    }
    QCOMPARE(runCount, 1);

    streamer.handleResponseLine(QStringLiteral("OK:RUN"));

    cnc::ProgramStatus done;
    done.state = QStringLiteral("IDLE");
    done.count = 0;
    done.index = 32;
    done.freeSlots = 32;
    streamer.handleStatus(done);
    QVERIFY(streamer.isFinished());
    QCOMPARE(finished.count(), 1);
}

void TestProgramStreamer::finishOnlyAfterAllLinesAndRunObserved()
{
    ProgramStreamer streamer;
    streamer.setProgram(makeLines(40));
    QSignalSpy finished(&streamer, &ProgramStreamer::finished);
    QSignalSpy streamingChanged(&streamer, &ProgramStreamer::streamingChanged);
    attach(streamer, finished, streamingChanged);

    streamer.uploadProgram();
    for (int i = 0; i < 32; ++i)
    {
        streamer.handleResponseLine(QStringLiteral("OK:ADD [x]"));
    }
    streamer.beginRun();
    streamer.handleResponseLine(QStringLiteral("OK:RUN"));

    /* all buffered lines executed but 8 lines not yet sent -> not finished */
    cnc::ProgramStatus idle;
    idle.state = QStringLiteral("IDLE");
    idle.count = 0;
    idle.index = 32;
    idle.freeSlots = 32;
    streamer.handleStatus(idle);
    QVERIFY(!streamer.isFinished());

    for (int i = 0; i < 8; ++i)
    {
        streamer.handleResponseLine(QStringLiteral("OK:ADD [x]"));
    }
    streamer.handleResponseLine(QStringLiteral("OK:RUN"));

    cnc::ProgramStatus done;
    done.state = QStringLiteral("IDLE");
    done.count = 0;
    done.index = 40;
    done.freeSlots = 32;
    streamer.handleStatus(done);
    QVERIFY(streamer.isFinished());
    QCOMPARE(finished.count(), 1);
}

void TestProgramStreamer::abortStopsStreamingAndClearsPending()
{
    ProgramStreamer streamer;
    streamer.setProgram(makeLines(100));
    QSignalSpy finished(&streamer, &ProgramStreamer::finished);
    QSignalSpy streamingChanged(&streamer, &ProgramStreamer::streamingChanged);
    attach(streamer, finished, streamingChanged);

    streamer.uploadProgram();
    streamer.beginRun();
    QVERIFY(streamer.isStreaming());

    streamer.abort();
    QVERIFY(!streamer.isStreaming());
    QVERIFY(!streamer.isFinished());
    QCOMPARE(streamer.pendingAdds(), 0);
    QVERIFY(streamingChanged.count() >= 1);
}

void TestProgramStreamer::addErrorStopsStreaming()
{
    ProgramStreamer streamer;
    streamer.setProgram(makeLines(100));
    QSignalSpy finished(&streamer, &ProgramStreamer::finished);
    QSignalSpy streamingChanged(&streamer, &ProgramStreamer::streamingChanged);
    attach(streamer, finished, streamingChanged);

    streamer.uploadProgram();
    for (int i = 0; i < 32; ++i)
    {
        streamer.handleResponseLine(QStringLiteral("OK:ADD [x]"));
    }
    streamer.beginRun();
    streamer.handleResponseLine(QStringLiteral("OK:RUN"));

    streamer.handleResponseLine(QStringLiteral("ERR:FULL [G1 X99 F600;]"));
    QVERIFY(!streamer.isStreaming());
    QCOMPARE(streamer.pendingAdds(), 0);
    QCOMPARE(finished.count(), 0);

    /* non-ADD errors (e.g. ERR:STATE [RUN;]) must not consume ADD budget */
    ProgramStreamer second;
    second.setProgram(makeLines(10));
    second.uploadProgram();
    QCOMPARE(second.pendingAdds(), 10);
    second.handleResponseLine(QStringLiteral("ERR:STATE [RUN;]"));
    QCOMPARE(second.pendingAdds(), 10);
}

QTEST_GUILESS_MAIN(TestProgramStreamer)
#include "test_programstreamer.moc"
