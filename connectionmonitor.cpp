#include "connectionmonitor.h"

#include <QtGlobal>

namespace
{
constexpr int kMaxBackoffMs = 60000;
}

ConnectionMonitor::ConnectionMonitor(QObject *parent)
    : QObject(parent)
{
    m_retryTimer.setSingleShot(true);
    connect(&m_retryTimer, &QTimer::timeout,
            this, &ConnectionMonitor::processRetry);
}

void ConnectionMonitor::setBackoff(int initialDelayMs, int maxDelayMs)
{
    const int initial = qBound(1, initialDelayMs, kMaxBackoffMs);
    m_initialDelayMs = initial;
    m_maxDelayMs = qBound(initial, maxDelayMs, kMaxBackoffMs);
}

int ConnectionMonitor::initialDelayMs() const
{
    return m_initialDelayMs;
}

int ConnectionMonitor::maxDelayMs() const
{
    return m_maxDelayMs;
}

ConnectionMonitor::State ConnectionMonitor::state() const
{
    return m_state;
}

QString ConnectionMonitor::portName() const
{
    return m_portName;
}

bool ConnectionMonitor::hasPort() const
{
    return !m_portName.isEmpty();
}

int ConnectionMonitor::attemptCount() const
{
    return m_attemptCount;
}

int ConnectionMonitor::currentDelayMs() const
{
    return m_currentDelayMs;
}

void ConnectionMonitor::setState(State state)
{
    if (m_state == state)
    {
        return;
    }

    m_state = state;
    emit stateChanged(m_state);
}

void ConnectionMonitor::processRetry()
{
    if (m_state != State::Reconnecting || m_portName.isEmpty())
    {
        return;
    }

    m_attemptCount++;
    emit reconnectRequested(m_portName);
}

void ConnectionMonitor::onManualConnected(const QString &portName)
{
    m_retryTimer.stop();
    m_portName = portName.trimmed();
    m_attemptCount = 0;
    m_currentDelayMs = 0;
    setState(State::Connected);
}

void ConnectionMonitor::onManualDisconnected()
{
    m_retryTimer.stop();
    m_portName.clear();
    m_attemptCount = 0;
    m_currentDelayMs = 0;
    setState(State::Disconnected);
}

void ConnectionMonitor::onUnexpectedDisconnect()
{
    if (m_state != State::Connected || m_portName.isEmpty())
    {
        return;
    }

    m_attemptCount = 0;
    m_currentDelayMs = m_initialDelayMs;
    setState(State::Reconnecting);
    m_retryTimer.start(m_currentDelayMs);
}

void ConnectionMonitor::onReconnectSucceeded()
{
    m_retryTimer.stop();
    m_attemptCount = 0;
    m_currentDelayMs = 0;
    setState(State::Connected);
}

void ConnectionMonitor::onReconnectFailed()
{
    if (m_state != State::Reconnecting)
    {
        return;
    }

    int nextDelay = m_currentDelayMs * 2;
    if (nextDelay < m_initialDelayMs)
    {
        nextDelay = m_initialDelayMs;
    }
    if (nextDelay > m_maxDelayMs)
    {
        nextDelay = m_maxDelayMs;
    }

    m_currentDelayMs = nextDelay;
    m_retryTimer.start(m_currentDelayMs);
}
