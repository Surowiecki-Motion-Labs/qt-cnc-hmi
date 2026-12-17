#ifndef CMDSCHEDULER_H
#define CMDSCHEDULER_H

#include <QObject>
#include <QQueue>
#include <QString>
#include <QTimer>

struct ScheduledCommand
{
    QString line;
    int delayAfterMs = 0;
};

/*
 * Non-blocking FIFO command scheduler for the serial link.
 * Replaces blocking sleepMs()/processEvents() sequences: each command is
 * emitted via commandReady() and the next one is sent after delayAfterMs.
 */
class CommandScheduler : public QObject
{
    Q_OBJECT

public:
    explicit CommandScheduler(QObject *parent = nullptr);

    void enqueue(const QString &line, int delayAfterMs = 0);
    void clear();
    bool isEmpty() const;
    int pendingCount() const;

signals:
    void commandReady(const QString &line);
    void drained();

private slots:
    void processNext();

private:
    QQueue<ScheduledCommand> m_queue;
    QTimer m_timer;
};

#endif // CMDSCHEDULER_H
