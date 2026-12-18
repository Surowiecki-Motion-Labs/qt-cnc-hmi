#include "hmitransport.h"

HmiTransport::HmiTransport(QObject *parent)
    : QObject(parent)
{
    connect(&m_serial, &QSerialPort::readyRead,
            this, &HmiTransport::readyRead);
    connect(&m_serial, &QSerialPort::errorOccurred,
            this, [this](QSerialPort::SerialPortError error) {
                if (error != QSerialPort::NoError && !m_tcpMode)
                {
                    emit errorOccurred(error);
                }
            });

    connect(&m_tcp, &QTcpSocket::readyRead,
            this, &HmiTransport::readyRead);
    connect(&m_tcp, &QTcpSocket::errorOccurred,
            this, &HmiTransport::handleTcpError);
    connect(&m_tcp, &QTcpSocket::disconnected,
            this, &HmiTransport::handleTcpDisconnected);
}

void HmiTransport::close()
{
    if (m_tcpMode)
    {
        m_tcpClosing = true;
        if (m_tcp.state() != QAbstractSocket::UnconnectedState)
        {
            m_tcp.abort();
        }
        m_tcpClosing = false;
        m_tcpMode = false;
    }

    if (m_serial.isOpen())
    {
        m_serial.close();
    }
}

bool HmiTransport::openSerial(const QString &portName, int baudRate)
{
    close();
    m_tcpMode = false;

    m_serial.setPortName(portName);
    m_serial.setBaudRate(baudRate);
    m_serial.setDataBits(QSerialPort::Data8);
    m_serial.setParity(QSerialPort::NoParity);
    m_serial.setStopBits(QSerialPort::OneStop);
    m_serial.setFlowControl(QSerialPort::NoFlowControl);

    if (!m_serial.open(QIODevice::ReadWrite))
    {
        return false;
    }

    m_portName = portName;
    return true;
}

bool HmiTransport::openTcp(const QString &host, quint16 port)
{
    close();
    m_tcp.connectToHost(host, port);
    if (!m_tcp.waitForConnected(2000))
    {
        m_tcpClosing = true;
        m_tcp.abort();
        m_tcpClosing = false;
        m_tcpMode = false;
        return false;
    }

    m_tcpMode = true;
    m_portName = QStringLiteral("tcp://%1:%2").arg(host).arg(port);
    return true;
}

bool HmiTransport::isOpen() const
{
    if (m_tcpMode)
    {
        return m_tcp.state() == QAbstractSocket::ConnectedState;
    }
    return m_serial.isOpen();
}

bool HmiTransport::isTcp() const
{
    return m_tcpMode;
}

QString HmiTransport::portName() const
{
    return m_portName;
}

QString HmiTransport::errorString() const
{
    if (m_tcpMode || m_tcp.state() != QAbstractSocket::UnconnectedState)
    {
        return m_tcp.errorString();
    }
    return m_serial.errorString();
}

qint64 HmiTransport::write(const QByteArray &data)
{
    if (m_tcpMode)
    {
        return m_tcp.write(data);
    }
    return m_serial.write(data);
}

QByteArray HmiTransport::readAll()
{
    if (m_tcpMode)
    {
        return m_tcp.readAll();
    }
    return m_serial.readAll();
}

void HmiTransport::flush()
{
    if (m_tcpMode)
    {
        m_tcp.flush();
    }
    else
    {
        m_serial.flush();
    }
}

void HmiTransport::setBaudRate(int baudRate)
{
    if (!m_tcpMode)
    {
        m_serial.setBaudRate(baudRate);
    }
}

void HmiTransport::handleTcpError(QAbstractSocket::SocketError socketError)
{
    if (!m_tcpMode || m_tcpClosing)
    {
        return;
    }

    switch (socketError)
    {
        case QAbstractSocket::RemoteHostClosedError:
            /* handled in handleTcpDisconnected() to emit exactly once */
            break;
        case QAbstractSocket::HostNotFoundError:
        case QAbstractSocket::ConnectionRefusedError:
            emit errorOccurred(QSerialPort::DeviceNotFoundError);
            break;
        case QAbstractSocket::SocketAccessError:
            emit errorOccurred(QSerialPort::PermissionError);
            break;
        default:
            emit errorOccurred(QSerialPort::ResourceError);
            break;
    }
}

void HmiTransport::handleTcpDisconnected()
{
    if (!m_tcpMode || m_tcpClosing)
    {
        return;
    }

    emit errorOccurred(QSerialPort::ResourceError);
}
