#include <QtTest/QtTest>
#include <QSignalSpy>

#include "connectionmonitor.h"

class TestConnectionMonitor : public QObject
{
    Q_OBJECT

private slots:
    void initialStateIsDisconnected();
    void manualConnectAndDisconnect();
    void unexpectedDisconnectStartsReconnecting();
    void failedAttemptsBackOffToMaximum();
    void successStopsRetriesAndResetsBackoff();
    void manualDisconnectCancelsPendingReconnect();
    void unexpectedDisconnectWithoutPortIsIgnored();
    void manualConnectDuringReconnectResetsState();
    void backoffIsClamped();
};

void TestConnectionMonitor::initialStateIsDisconnected()
{
    ConnectionMonitor monitor;

    QCOMPARE(monitor.state(), ConnectionMonitor::State::Disconnected);
    QVERIFY(!monitor.hasPort());
    QVERIFY(monitor.portName().isEmpty());
    QCOMPARE(monitor.attemptCount(), 0);
    QCOMPARE(monitor.currentDelayMs(), 0);
    QCOMPARE(monitor.initialDelayMs(), 500);
    QCOMPARE(monitor.maxDelayMs(), 5000);
}

void TestConnectionMonitor::manualConnectAndDisconnect()
{
    ConnectionMonitor monitor;
    QSignalSpy stateSpy(&monitor, &ConnectionMonitor::stateChanged);
    QSignalSpy reconnectSpy(&monitor, &ConnectionMonitor::reconnectRequested);

    monitor.onManualConnected(QStringLiteral("COM7"));
    QCOMPARE(monitor.state(), ConnectionMonitor::State::Connected);
    QVERIFY(monitor.hasPort());
    QCOMPARE(monitor.portName(), QStringLiteral("COM7"));
    QCOMPARE(stateSpy.count(), 1);
    QCOMPARE(reconnectSpy.count(), 0);

    monitor.onManualDisconnected();
    QCOMPARE(monitor.state(), ConnectionMonitor::State::Disconnected);
    QVERIFY(!monitor.hasPort());
    QCOMPARE(stateSpy.count(), 2);
    QTest::qWait(40);
    QCOMPARE(reconnectSpy.count(), 0);
}

void TestConnectionMonitor::unexpectedDisconnectStartsReconnecting()
{
    ConnectionMonitor monitor;
    monitor.setBackoff(20, 80);
    QSignalSpy stateSpy(&monitor, &ConnectionMonitor::stateChanged);
    QSignalSpy reconnectSpy(&monitor, &ConnectionMonitor::reconnectRequested);

    monitor.onManualConnected(QStringLiteral("COM3"));
    monitor.onUnexpectedDisconnect();

    QCOMPARE(monitor.state(), ConnectionMonitor::State::Reconnecting);
    QCOMPARE(monitor.portName(), QStringLiteral("COM3"));
    QVERIFY(monitor.attemptCount() == 0);
    QCOMPARE(monitor.currentDelayMs(), 20);
    QCOMPARE(stateSpy.count(), 2); /* Connected -> Reconnecting */

    QTRY_COMPARE_WITH_TIMEOUT(reconnectSpy.count(), 1, 1000);
    QCOMPARE(reconnectSpy.at(0).at(0).toString(), QStringLiteral("COM3"));
    QCOMPARE(monitor.attemptCount(), 1);

    /* second unexpected signal while reconnecting must not reset the timer */
    monitor.onUnexpectedDisconnect();
    QCOMPARE(monitor.attemptCount(), 1);
}

void TestConnectionMonitor::failedAttemptsBackOffToMaximum()
{
    ConnectionMonitor monitor;
    monitor.setBackoff(15, 60);
    QSignalSpy reconnectSpy(&monitor, &ConnectionMonitor::reconnectRequested);

    monitor.onManualConnected(QStringLiteral("COM9"));
    monitor.onUnexpectedDisconnect();

    const int expectedDelays[] = { 15, 30, 60, 60 };
    for (int i = 0; i < 4; ++i)
    {
        QTRY_COMPARE_WITH_TIMEOUT(reconnectSpy.count(), i + 1, 1000);
        QCOMPARE(monitor.attemptCount(), i + 1);
        QCOMPARE(monitor.currentDelayMs(), expectedDelays[i]);
        monitor.onReconnectFailed();
        const int expectedNext[] = { 30, 60, 60, 60 };
        QCOMPARE(monitor.currentDelayMs(), expectedNext[i]);
        QCOMPARE(monitor.state(), ConnectionMonitor::State::Reconnecting);
    }

    QTRY_COMPARE_WITH_TIMEOUT(reconnectSpy.count(), 5, 1000);
    QCOMPARE(monitor.attemptCount(), 5);
}

void TestConnectionMonitor::successStopsRetriesAndResetsBackoff()
{
    ConnectionMonitor monitor;
    monitor.setBackoff(15, 60);
    QSignalSpy reconnectSpy(&monitor, &ConnectionMonitor::reconnectRequested);
    QSignalSpy stateSpy(&monitor, &ConnectionMonitor::stateChanged);

    monitor.onManualConnected(QStringLiteral("COM4"));
    monitor.onUnexpectedDisconnect();

    QTRY_COMPARE_WITH_TIMEOUT(reconnectSpy.count(), 1, 1000);
    monitor.onReconnectFailed();
    QTRY_COMPARE_WITH_TIMEOUT(reconnectSpy.count(), 2, 1000);

    monitor.onReconnectSucceeded();
    QCOMPARE(monitor.state(), ConnectionMonitor::State::Connected);
    QCOMPARE(monitor.attemptCount(), 0);
    QCOMPARE(monitor.currentDelayMs(), 0);
    QVERIFY(monitor.hasPort());
    QCOMPARE(monitor.portName(), QStringLiteral("COM4"));

    const int countAtSuccess = reconnectSpy.count();
    QTest::qWait(80);
    QCOMPARE(reconnectSpy.count(), countAtSuccess);
    QVERIFY(stateSpy.count() >= 3);
}

void TestConnectionMonitor::manualDisconnectCancelsPendingReconnect()
{
    ConnectionMonitor monitor;
    monitor.setBackoff(25, 100);
    QSignalSpy reconnectSpy(&monitor, &ConnectionMonitor::reconnectRequested);

    monitor.onManualConnected(QStringLiteral("COM5"));
    monitor.onUnexpectedDisconnect();
    QCOMPARE(monitor.state(), ConnectionMonitor::State::Reconnecting);

    monitor.onManualDisconnected();
    QCOMPARE(monitor.state(), ConnectionMonitor::State::Disconnected);
    QVERIFY(!monitor.hasPort());

    QTest::qWait(80);
    QCOMPARE(reconnectSpy.count(), 0);
}

void TestConnectionMonitor::unexpectedDisconnectWithoutPortIsIgnored()
{
    ConnectionMonitor monitor;
    monitor.setBackoff(10, 40);
    QSignalSpy reconnectSpy(&monitor, &ConnectionMonitor::reconnectRequested);
    QSignalSpy stateSpy(&monitor, &ConnectionMonitor::stateChanged);

    monitor.onUnexpectedDisconnect();

    QCOMPARE(monitor.state(), ConnectionMonitor::State::Disconnected);
    QTest::qWait(50);
    QCOMPARE(reconnectSpy.count(), 0);
    QCOMPARE(stateSpy.count(), 0);
}

void TestConnectionMonitor::manualConnectDuringReconnectResetsState()
{
    ConnectionMonitor monitor;
    monitor.setBackoff(20, 80);
    QSignalSpy reconnectSpy(&monitor, &ConnectionMonitor::reconnectRequested);

    monitor.onManualConnected(QStringLiteral("COM2"));
    monitor.onUnexpectedDisconnect();
    QTRY_COMPARE_WITH_TIMEOUT(reconnectSpy.count(), 1, 1000);
    monitor.onReconnectFailed();
    QCOMPARE(monitor.attemptCount(), 1);
    QVERIFY(monitor.currentDelayMs() > 20);

    monitor.onManualConnected(QStringLiteral("COM8"));
    QCOMPARE(monitor.state(), ConnectionMonitor::State::Connected);
    QCOMPARE(monitor.portName(), QStringLiteral("COM8"));
    QCOMPARE(monitor.attemptCount(), 0);
    QCOMPARE(monitor.currentDelayMs(), 0);

    const int countAtConnect = reconnectSpy.count();
    QTest::qWait(80);
    QCOMPARE(reconnectSpy.count(), countAtConnect);
}

void TestConnectionMonitor::backoffIsClamped()
{
    ConnectionMonitor monitor;

    monitor.setBackoff(0, 10); /* initial clamped to >=1, max >= initial */
    QVERIFY(monitor.initialDelayMs() >= 1);
    QVERIFY(monitor.maxDelayMs() >= monitor.initialDelayMs());

    monitor.setBackoff(500, 100); /* max below initial -> raised to initial */
    QCOMPARE(monitor.initialDelayMs(), 500);
    QCOMPARE(monitor.maxDelayMs(), 500);

    monitor.setBackoff(100000, 200000);
    QCOMPARE(monitor.initialDelayMs(), 60000);
    QCOMPARE(monitor.maxDelayMs(), 60000);
}

QTEST_GUILESS_MAIN(TestConnectionMonitor)
#include "test_connectionmonitor.moc"
