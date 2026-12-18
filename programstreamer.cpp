#include "programstreamer.h"

#include <QtGlobal>

namespace
{
constexpr int kClearDelayMs = 10;
}

ProgramStreamer::ProgramStreamer(QObject *parent)
    : QObject(parent)
{
}

static int clampInt(int value, int minValue, int maxValue)
{
    return qBound(minValue, value, maxValue);
}

void ProgramStreamer::configure(int bufferCapacity,
                                int initialChunkSize,
                                int refillChunkSize,
                                int refillThreshold,
                                int addDelayMs)
{
    m_bufferCapacity = clampInt(bufferCapacity, 1, 32);
    m_initialChunkSize = clampInt(initialChunkSize, 1, m_bufferCapacity);
    m_refillChunkSize = clampInt(refillChunkSize, 1, m_bufferCapacity);
    m_refillThreshold = clampInt(refillThreshold, 1, m_bufferCapacity);
    m_addDelayMs = clampInt(addDelayMs, 0, 1000);
}

int ProgramStreamer::bufferCapacity() const
{
    return m_bufferCapacity;
}

int ProgramStreamer::initialChunkSize() const
{
    return m_initialChunkSize;
}

int ProgramStreamer::refillChunkSize() const
{
    return m_refillChunkSize;
}

int ProgramStreamer::refillThreshold() const
{
    return m_refillThreshold;
}

int ProgramStreamer::addDelayMs() const
{
    return m_addDelayMs;
}

void ProgramStreamer::setProgram(const QStringList &lines)
{
    if (m_streaming)
    {
        abort();
    }

    m_lines = lines;
    m_nextLine = 0;
    m_pendingAdds = 0;
    m_runOutstanding = false;
    m_sawRunAccepted = false;
    m_finished = false;
}

void ProgramStreamer::clearProgram()
{
    abort();
    m_lines.clear();
    m_nextLine = 0;
    m_pendingAdds = 0;
    m_finished = false;
}

bool ProgramStreamer::hasProgram() const
{
    return !m_lines.isEmpty();
}

int ProgramStreamer::totalLines() const
{
    return m_lines.size();
}

int ProgramStreamer::nextLineIndex() const
{
    return m_nextLine;
}

int ProgramStreamer::pendingAdds() const
{
    return m_pendingAdds;
}

bool ProgramStreamer::isStreaming() const
{
    return m_streaming;
}

bool ProgramStreamer::isFinished() const
{
    return m_finished;
}

bool ProgramStreamer::needsRefill() const
{
    return m_streaming && (m_nextLine < m_lines.size());
}

void ProgramStreamer::emitCommand(const QString &line, int delayAfterMs)
{
    emit commandReady(line, delayAfterMs);
}

void ProgramStreamer::issueAdds(int count)
{
    int added = 0;

    for (int i = 0; i < count && m_nextLine < m_lines.size(); ++i)
    {
        const int index = m_nextLine;
        emitCommand(QStringLiteral("ADD:") + m_lines.at(index), m_addDelayMs);
        m_nextLine++;
        m_pendingAdds++;
        added++;
    }

    if (added > 0 && m_streaming)
    {
        emit logMessage(QStringLiteral("[APP] Dosłano porcję: %1 linii").arg(added));
    }
}

void ProgramStreamer::uploadProgram()
{
    if (m_streaming)
    {
        abort();
    }

    m_nextLine = 0;
    m_pendingAdds = 0;
    m_runOutstanding = false;
    m_sawRunAccepted = false;
    m_finished = false;

    emitCommand(QStringLiteral("CLEAR;"), kClearDelayMs);

    const int chunk = qMin(m_initialChunkSize,
                           qMin(m_bufferCapacity, m_lines.size()));
    const int before = m_nextLine;
    issueAdds(chunk);
    const int queued = m_nextLine - before;
    const int remaining = m_lines.size() - m_nextLine;

    emit logMessage(QStringLiteral("[APP] Załadowano pierwszą porcję programu: %1 linii")
                        .arg(queued));
    emit logMessage(QStringLiteral("[APP] Pozostało do późniejszego dosłania: %1")
                        .arg(remaining));
}

void ProgramStreamer::beginRun()
{
    if (!hasProgram() || m_streaming)
    {
        return;
    }

    if (m_nextLine == 0 && m_pendingAdds == 0)
    {
        uploadProgram();
    }

    m_streaming = true;
    m_finished = false;
    m_sawRunAccepted = false;
    m_runOutstanding = true;

    emitCommand(QStringLiteral("RUN;"), 0);
    emit streamingChanged(true);
    emit logMessage(QStringLiteral("[APP] Rozpoczęto streaming programu"));
}

void ProgramStreamer::finish()
{
    m_streaming = false;
    m_finished = true;
    m_runOutstanding = false;

    emit streamingChanged(false);
    emit logMessage(QStringLiteral("[APP] Program zakończony"));
    emit finished();
}

bool ProgramStreamer::isNonAddError(const QString &line)
{
    return line.startsWith(QStringLiteral("ERR:STATE [RUN"))
        || line.startsWith(QStringLiteral("ERR:STATE [PAUSE"))
        || line.startsWith(QStringLiteral("ERR:STATE [RESUME"))
        || line.startsWith(QStringLiteral("ERR:STATE [CLEAR"))
        || line.startsWith(QStringLiteral("ERR:STATE [STOP"))
        || line.startsWith(QStringLiteral("ERR:FOVR"))
        || line.startsWith(QStringLiteral("ERR:SOVR"))
        || line.startsWith(QStringLiteral("ERR:OVF"))
        || line.startsWith(QStringLiteral("ERR:RTSTATUS"))
        || line.startsWith(QStringLiteral("ERR:UNKNOWN"));
}

void ProgramStreamer::handleResponseLine(const QString &line)
{
    if (line.startsWith(QStringLiteral("OK:ADD")))
    {
        if (m_pendingAdds > 0)
        {
            m_pendingAdds--;
        }
        return;
    }

    if (line.startsWith(QStringLiteral("OK:RUN")))
    {
        m_runOutstanding = false;
        m_sawRunAccepted = true;
        return;
    }

    if (line.startsWith(QStringLiteral("ERR:STATE [RUN")))
    {
        m_runOutstanding = false;
        return;
    }

    if (line.startsWith(QStringLiteral("ERR:")) &&
        !isNonAddError(line) &&
        (m_pendingAdds > 0 || m_streaming))
    {
        if (m_pendingAdds > 0)
        {
            m_pendingAdds--;
        }
        emit logMessage(QStringLiteral("[APP] Błąd ADD podczas streamingu: ") + line);
        abort();
    }
}

void ProgramStreamer::handleStatus(const cnc::ProgramStatus &status)
{
    if (!m_streaming)
    {
        return;
    }

    if (status.state == QStringLiteral("RUNNING") ||
        status.state == QStringLiteral("PAUSED"))
    {
        m_sawRunAccepted = true;
    }

    const bool drained = (m_nextLine >= m_lines.size() && m_pendingAdds == 0);
    if (m_sawRunAccepted && status.state == QStringLiteral("IDLE") && drained)
    {
        finish();
        return;
    }

    if (status.freeSlots >= 0 && m_nextLine < m_lines.size())
    {
        int freeSlots = status.freeSlots - m_pendingAdds;
        if (freeSlots < 0)
        {
            freeSlots = 0;
        }

        if (freeSlots >= m_refillThreshold)
        {
            const int remaining = m_lines.size() - m_nextLine;
            const int count = qMin(freeSlots, qMin(m_refillChunkSize, remaining));
            if (count > 0)
            {
                issueAdds(count);
            }
        }
    }

    if (status.state == QStringLiteral("IDLE") && !m_runOutstanding)
    {
        const bool moreWork = (m_nextLine < m_lines.size() || m_pendingAdds > 0);
        if (moreWork && (m_pendingAdds > 0 || status.count > 0))
        {
            emitCommand(QStringLiteral("RUN;"), 0);
            m_runOutstanding = true;
            emit logMessage(QStringLiteral("[APP] Wznowiono streaming po opróżnieniu bufora STM32"));
        }
    }
}

void ProgramStreamer::abort()
{
    const bool wasStreaming = m_streaming;

    m_streaming = false;
    m_finished = false;
    m_runOutstanding = false;
    m_sawRunAccepted = false;
    m_pendingAdds = 0;

    if (wasStreaming)
    {
        emit streamingChanged(false);
    }
}
