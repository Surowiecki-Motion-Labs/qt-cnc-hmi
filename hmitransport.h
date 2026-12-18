#ifndef HMITRANSPORT_H
#define HMITRANSPORT_H

#include <QByteArray>
#include <QObject>
#include <QSerialPort>
#include <QString>
#include <QTcpSocket>

/*
 * Unified transport for the HMI: real serial port (COM) or the simulator TCP
 * bridge (tcp://host:port). Both modes expose QIODevice-like operations and the
 * same readyRead/errorOccurred signals so MainWindow reconnect logic works for
 * both.
 */
class HmiTransport : public QObject
{
    Q_OBJECT

public:
    explicit HmiTransport(QObject *parent = nullptr);

    bool openSerial(const QString &portName, int baudRate);
    bool openTcp(const QString &host, quint16 port);
    void close();

    bool isOpen() const;
    bool isTcp() const;
    QString portName() const;
    QString errorString() const;

    qint64 write(const QByteArray &data);
    QByteArray readAll();
    void flush();
    void setBaudRate(int baudRate);

signals:
    void readyRead();
    void errorOccurred(QSerialPort::SerialPortError error);

private slots:
    void handleTcpError(QAbstractSocket::SocketError socketError);
    void handleTcpDisconnected();

private:
    QSerialPort m_serial;
    QTcpSocket m_tcp;
    bool m_tcpMode = false;
    bool m_tcpClosing = false;
    QString m_portName;
};

#endif // HMITRANSPORT_H
