#include "cmdscheduler.h"

CommandScheduler::CommandScheduler(QObject *parent)
    : QObject(parent)
{
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &CommandScheduler::processNext);
}

void CommandScheduler::enqueue(const QString &line, int delayAfterMs)
{
    ScheduledCommand cmd;
    cmd.line = line;
    cmd.delayAfterMs = (delayAfterMs < 0) ? 0 : delayAfterMs;

    m_queue.enqueue(cmd);

    if (!m_timer.isActive())
    {
        m_timer.start(0);
    }
}

void CommandScheduler::clear()
{
    m_timer.stop();
    m_queue.clear();
}

bool CommandScheduler::isEmpty() const
{
    return m_queue.isEmpty();
}

int CommandScheduler::pendingCount() const
{
    return m_queue.size();
}

void CommandScheduler::processNext()
{
    if (m_queue.isEmpty())
    {
        emit drained();
        return;
    }

    const ScheduledCommand cmd = m_queue.dequeue();
    emit commandReady(cmd.line);

    if (m_queue.isEmpty())
    {
        emit drained();
        return;
    }

    m_timer.start(cmd.delayAfterMs);
}
