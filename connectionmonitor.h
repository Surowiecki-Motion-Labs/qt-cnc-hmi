#ifndef CONNECTIONMONITOR_H
#define CONNECTIONMONITOR_H

#include <QObject>
#include <QString>
#include <QTimer>

/*
 * Pure reconnect policy for the serial link (issue #6).
 *
 * A manual disconnect stops all retries. An unexpected disconnect while
 * connected enters Reconnecting and emits reconnectRequested(portName) with
 * exponential backoff (initialDelayMs, doubled on each failed attempt up to
 * maxDelayMs). A successful reconnect returns to Connected and resets the
 * backoff.
 */
class ConnectionMonitor : public QObject
{
    Q_OBJECT

public:
    enum class State
    {
        Disconnected,
        Connected,
        Reconnecting
    };
    Q_ENUM(State)

    explicit ConnectionMonitor(QObject *parent = nullptr);

    void setBackoff(int initialDelayMs, int maxDelayMs);
    int initialDelayMs() const;
    int maxDelayMs() const;

    State state() const;
    QString portName() const;
    bool hasPort() const;
    int attemptCount() const;
    int currentDelayMs() const;

    void onManualConnected(const QString &portName);
    void onManualDisconnected();
    void onUnexpectedDisconnect();
    void onReconnectSucceeded();
    void onReconnectFailed();

signals:
    void stateChanged(ConnectionMonitor::State state);
    void reconnectRequested(const QString &portName);

private:
    void setState(State state);
    void processRetry();

    State m_state = State::Disconnected;
    QString m_portName;
    QTimer m_retryTimer;

    int m_initialDelayMs = 500;
    int m_maxDelayMs = 5000;
    int m_currentDelayMs = 0;
    int m_attemptCount = 0;
};

#endif // CONNECTIONMONITOR_H
