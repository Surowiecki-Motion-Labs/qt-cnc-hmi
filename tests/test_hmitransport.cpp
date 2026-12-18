#include <QtTest/QtTest>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>

#include "hmitransport.h"

class TestHmiTransport : public QObject
{
    Q_OBJECT

private slots:
    void tcpRoundTripAndErrorOnRemoteClose();
    void tcpInvalidEndpointFails();
    void tcpReconnectWorks();
};

static QTcpSocket *waitForServerConnection(QTcpServer &server, int timeoutMs = 2000)
{
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < timeoutMs)
    {
        QCoreApplication::processEvents();
        if (server.hasPendingConnections())
        {
            return server.nextPendingConnection();
        }
        QTest::qWait(5);
    }
    return nullptr;
}

void TestHmiTransport::tcpRoundTripAndErrorOnRemoteClose()
{
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost, 0));
    const quint16 port = server.serverPort();

    HmiTransport transport;
    QVERIFY(transport.openTcp(QStringLiteral("127.0.0.1"), port));
    QVERIFY(transport.isOpen());
    QVERIFY(transport.isTcp());
    QCOMPARE(transport.portName(), QStringLiteral("tcp://127.0.0.1:%1").arg(port));

    QTcpSocket *peer = waitForServerConnection(server);
    QVERIFY(peer != nullptr);

    QSignalSpy ready(&transport, &HmiTransport::readyRead);
    peer->write("HELLO\r\n");
    peer->flush();
    QTRY_VERIFY_WITH_TIMEOUT(ready.count() >= 1, 1000);
    QByteArray received = transport.readAll();
    while (!received.contains("HELLO") && ready.wait(100))
    {
        received += transport.readAll();
    }
    QCOMPARE(received, QByteArray("HELLO\r\n"));

    QSignalSpy peerReady(peer, &QTcpSocket::readyRead);
    QCOMPARE(transport.write(QByteArray("PING\r\n")), qint64(6));
    transport.flush();
    QTRY_VERIFY_WITH_TIMEOUT(peerReady.count() >= 1, 1000);
    QCOMPARE(peer->readAll(), QByteArray("PING\r\n"));

    QSignalSpy errors(&transport, &HmiTransport::errorOccurred);
    peer->disconnectFromHost();
    peer->waitForDisconnected(1000);
    QTRY_VERIFY_WITH_TIMEOUT(errors.count() >= 1, 1500);
    QCOMPARE(errors.at(0).at(0).value<QSerialPort::SerialPortError>(),
             QSerialPort::ResourceError);

    QVERIFY(!transport.isOpen());
}

void TestHmiTransport::tcpInvalidEndpointFails()
{
    HmiTransport transport;
    QVERIFY(!transport.openTcp(QStringLiteral("127.0.0.1"), 1));
    QVERIFY(!transport.isOpen());
    QVERIFY(!transport.isTcp());
}

void TestHmiTransport::tcpReconnectWorks()
{
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost, 0));
    const quint16 port = server.serverPort();

    HmiTransport transport;
    QVERIFY(transport.openTcp(QStringLiteral("127.0.0.1"), port));
    QTcpSocket *peer1 = waitForServerConnection(server);
    QVERIFY(peer1 != nullptr);
    peer1->disconnectFromHost();
    peer1->waitForDisconnected(1000);
    QTest::qWait(50);
    transport.close();

    QVERIFY(transport.openTcp(QStringLiteral("127.0.0.1"), port));
    QTcpSocket *peer2 = waitForServerConnection(server);
    QVERIFY(peer2 != nullptr);
    QVERIFY(transport.isOpen());

    QSignalSpy ready(&transport, &HmiTransport::readyRead);
    peer2->write("AGAIN\r\n");
    QTRY_VERIFY_WITH_TIMEOUT(ready.count() >= 1, 1000);
    QCOMPARE(transport.readAll(), QByteArray("AGAIN\r\n"));
}

QTEST_GUILESS_MAIN(TestHmiTransport)
#include "test_hmitransport.moc"
