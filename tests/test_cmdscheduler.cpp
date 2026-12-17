#include <QtTest/QtTest>
#include <QElapsedTimer>
#include <QSignalSpy>

#include "cmdscheduler.h"

class TestCommandScheduler : public QObject
{
    Q_OBJECT

private slots:
    void deliversCommandsInOrder();
    void respectsDelayBetweenCommands();
    void emptyQueueEmitsNothing();
    void clearDropsPendingCommands();
    void pendingCountTracksQueue();
    void zeroDelayBurstDoesNotDropCommands();
};

void TestCommandScheduler::deliversCommandsInOrder()
{
    CommandScheduler scheduler;
    QSignalSpy ready(&scheduler, &CommandScheduler::commandReady);
    QSignalSpy drained(&scheduler, &CommandScheduler::drained);

    scheduler.enqueue(QStringLiteral("A;"));
    scheduler.enqueue(QStringLiteral("B;"));
    scheduler.enqueue(QStringLiteral("C;"));

    QTRY_COMPARE_WITH_TIMEOUT(ready.count(), 3, 1000);
    QCOMPARE(ready.at(0).at(0).toString(), QStringLiteral("A;"));
    QCOMPARE(ready.at(1).at(0).toString(), QStringLiteral("B;"));
    QCOMPARE(ready.at(2).at(0).toString(), QStringLiteral("C;"));

    QTRY_COMPARE_WITH_TIMEOUT(drained.count(), 1, 1000);
    QVERIFY(scheduler.isEmpty());
}

void TestCommandScheduler::respectsDelayBetweenCommands()
{
    CommandScheduler scheduler;
    QSignalSpy ready(&scheduler, &CommandScheduler::commandReady);
    QSignalSpy drained(&scheduler, &CommandScheduler::drained);
    QElapsedTimer timer;

    timer.start();
    scheduler.enqueue(QStringLiteral("FIRST;"), 60);
    scheduler.enqueue(QStringLiteral("SECOND;"), 0);

    QTRY_COMPARE_WITH_TIMEOUT(ready.count(), 1, 500);
    /* first command is emitted immediately; second waits for the delay */
    QVERIFY(timer.elapsed() < 40);

    QTRY_COMPARE_WITH_TIMEOUT(drained.count(), 1, 1000);
    QVERIFY(timer.elapsed() >= 50);
    QCOMPARE(ready.at(0).at(0).toString(), QStringLiteral("FIRST;"));
    QCOMPARE(ready.at(1).at(0).toString(), QStringLiteral("SECOND;"));
}

void TestCommandScheduler::emptyQueueEmitsNothing()
{
    CommandScheduler scheduler;
    QSignalSpy ready(&scheduler, &CommandScheduler::commandReady);
    QSignalSpy drained(&scheduler, &CommandScheduler::drained);

    QTest::qWait(30);

    QCOMPARE(ready.count(), 0);
    QCOMPARE(drained.count(), 0);
    QVERIFY(scheduler.isEmpty());
    QCOMPARE(scheduler.pendingCount(), 0);
}

void TestCommandScheduler::clearDropsPendingCommands()
{
    CommandScheduler scheduler;
    QSignalSpy ready(&scheduler, &CommandScheduler::commandReady);
    QSignalSpy drained(&scheduler, &CommandScheduler::drained);

    scheduler.enqueue(QStringLiteral("A;"), 60);
    scheduler.enqueue(QStringLiteral("B;"));
    scheduler.enqueue(QStringLiteral("C;"));

    QTRY_COMPARE_WITH_TIMEOUT(ready.count(), 1, 500);

    scheduler.clear();
    QTest::qWait(100);

    QCOMPARE(ready.count(), 1);
    QCOMPARE(drained.count(), 0);
    QVERIFY(scheduler.isEmpty());

    /* scheduler is reusable afterwards */
    scheduler.enqueue(QStringLiteral("D;"));
    QTRY_COMPARE_WITH_TIMEOUT(drained.count(), 1, 500);
    QCOMPARE(ready.count(), 2);
    QCOMPARE(ready.at(1).at(0).toString(), QStringLiteral("D;"));
}

void TestCommandScheduler::pendingCountTracksQueue()
{
    CommandScheduler scheduler;
    QSignalSpy drained(&scheduler, &CommandScheduler::drained);

    scheduler.enqueue(QStringLiteral("1;"));
    scheduler.enqueue(QStringLiteral("2;"));
    QCOMPARE(scheduler.pendingCount(), 2);
    QVERIFY(!scheduler.isEmpty());

    QTRY_COMPARE_WITH_TIMEOUT(drained.count(), 1, 1000);
    QCOMPARE(scheduler.pendingCount(), 0);
}

void TestCommandScheduler::zeroDelayBurstDoesNotDropCommands()
{
    CommandScheduler scheduler;
    QSignalSpy ready(&scheduler, &CommandScheduler::commandReady);
    QSignalSpy drained(&scheduler, &CommandScheduler::drained);

    for (int i = 0; i < 32; ++i)
    {
        scheduler.enqueue(QStringLiteral("ADD:LINE%1;").arg(i));
    }

    QTRY_COMPARE_WITH_TIMEOUT(drained.count(), 1, 1000);
    QCOMPARE(ready.count(), 32);
    QCOMPARE(ready.at(0).at(0).toString(), QStringLiteral("ADD:LINE0;"));
    QCOMPARE(ready.at(31).at(0).toString(), QStringLiteral("ADD:LINE31;"));
}

QTEST_GUILESS_MAIN(TestCommandScheduler)
#include "test_cmdscheduler.moc"
