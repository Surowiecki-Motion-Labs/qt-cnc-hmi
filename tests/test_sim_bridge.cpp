#include <QtTest/QtTest>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QProcess>
#include <QTcpServer>

#include "hmitransport.h"

/*
 * Optional end-to-end HMI transport <-> real cnc-sim TCP bridge test.
 * Set CNC_SIM_EXE to the cnc-sim executable (supports --tcp PORT).
 */
class TestSimBridge : public QObject
{
    Q_OBJECT

private slots:
    void realSimulatorTcpBridgeAndReconnect();
};

static bool waitForReady(HmiTransport &transport, int timeoutMs = 2000)
{
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < timeoutMs)
    {
        QCoreApplication::processEvents();
        if (!transport.readAll().isEmpty())
        {
            return true;
        }
        QTest::qWait(5);
    }
    return false;
}

static QByteArray exchange(HmiTransport &transport, const QByteArray &line, int timeoutMs = 2000)
{
    QByteArray out;
    transport.write(line + "\r\n");
    transport.flush();

    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < timeoutMs)
    {
        QCoreApplication::processEvents();
        out += transport.readAll();
        if (out.contains('\n'))
        {
            break;
        }
        QTest::qWait(5);
    }
    return out;
}

void TestSimBridge::realSimulatorTcpBridgeAndReconnect()
{
    const QString exe = qEnvironmentVariable("CNC_SIM_EXE");
    if (exe.isEmpty() || !QFileInfo::exists(exe))
    {
        QSKIP("CNC_SIM_EXE not set; skipping real simulator bridge test");
    }

    QTcpServer probe;
    QVERIFY(probe.listen(QHostAddress::LocalHost, 0));
    const quint16 port = probe.serverPort();
    probe.close();

    QProcess sim;
    sim.start(exe, QStringList() << QStringLiteral("--tcp") << QString::number(port));
    QVERIFY(sim.waitForStarted(3000));

    /* wait for the listening banner */
    QByteArray banner;
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < 3000 && !banner.contains("listening"))
    {
        sim.waitForReadyRead(50);
        banner += sim.readAllStandardOutput();
    }
    QVERIFY2(banner.contains("listening"), banner.constData());

    HmiTransport transport;
    QVERIFY(transport.openTcp(QStringLiteral("127.0.0.1"), port));

    const QByteArray ver = exchange(transport, "VER;");
    QVERIFY2(ver.startsWith("VER:"), ver.constData());

    const QByteArray m3 = exchange(transport, "GC:M3 S6000;");
    QVERIFY2(m3.contains("OK:GC"), m3.constData());

    const QByteArray rt = exchange(transport, "RTSTATUS;");
    QVERIFY2(rt.contains("SPON=1;"), rt.constData());
    QVERIFY2(rt.contains("SPWM=300;SENA=1;"), rt.constData());

    /* simulate link drop and reconnect to the same simulator process */
    transport.close();
    QTest::qWait(100);

    QVERIFY(transport.openTcp(QStringLiteral("127.0.0.1"), port));
    const QByteArray ver2 = exchange(transport, "VER;");
    QVERIFY2(ver2.startsWith("VER:"), ver2.constData());

    /* machine state persists across reconnect */
    const QByteArray rt2 = exchange(transport, "RTSTATUS;");
    QVERIFY2(rt2.contains("SPON=1;"), rt2.constData());

    transport.close();
    sim.kill();
    sim.waitForFinished(1000);
}

QTEST_GUILESS_MAIN(TestSimBridge)
#include "test_sim_bridge.moc"
