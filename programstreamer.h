#ifndef PROGRAMSTREAMER_H
#define PROGRAMSTREAMER_H

#include <QObject>
#include <QStringList>

#include "cncprotocol.h"

/*
 * Pure streaming state machine for uploading/running large programs through
 * the 32-line firmware program buffer (issue #13).
 *
 * Uploads the initial chunk (up to the whole 32-line buffer), then refills all
 * free slots on every STATUS report while the program runs. Pending ADD
 * commands are subtracted from FREE so stale status snapshots cannot overfill
 * the firmware buffer. When the firmware drains to IDLE with lines still left
 * to send, ADD lines are queued first and RUN is appended after them.
 */
class ProgramStreamer : public QObject
{
    Q_OBJECT

public:
    explicit ProgramStreamer(QObject *parent = nullptr);

    void configure(int bufferCapacity,
                   int initialChunkSize,
                   int refillChunkSize,
                   int refillThreshold,
                   int addDelayMs);

    int bufferCapacity() const;
    int initialChunkSize() const;
    int refillChunkSize() const;
    int refillThreshold() const;
    int addDelayMs() const;

    void setProgram(const QStringList &lines);
    void clearProgram();
    bool hasProgram() const;
    int totalLines() const;
    int nextLineIndex() const;
    int pendingAdds() const;
    bool isStreaming() const;
    bool isFinished() const;

    /* Streaming is active and there are still program lines to dispatch. */
    bool needsRefill() const;

    /* Starts a fresh upload: CLEAR followed by the initial ADD chunk. */
    void uploadProgram();

    /* Starts execution; queues RUN after any commands already emitted. */
    void beginRun();

    /* Feeds a parsed STATUS response; refills and resumes RUN as needed. */
    void handleStatus(const cnc::ProgramStatus &status);

    /* Tracks ACK/ERR responses for emitted commands (OK:ADD, OK:RUN, ...). */
    void handleResponseLine(const QString &line);

    /* Stops streaming without declaring the program finished (STOP/JOG). */
    void abort();

signals:
    void commandReady(const QString &line, int delayAfterMs);
    void logMessage(const QString &message);
    void streamingChanged(bool active);
    void finished();

private:
    void emitCommand(const QString &line, int delayAfterMs);
    void issueAdds(int count);
    void finish();
    static bool isNonAddError(const QString &line);

    QStringList m_lines;
    int m_nextLine = 0;
    int m_pendingAdds = 0;

    int m_bufferCapacity = 32;
    int m_initialChunkSize = 32;
    int m_refillChunkSize = 32;
    int m_refillThreshold = 1;
    int m_addDelayMs = 2;

    bool m_streaming = false;
    bool m_finished = false;
    bool m_runOutstanding = false;
    bool m_sawRunAccepted = false;
};

#endif // PROGRAMSTREAMER_H
