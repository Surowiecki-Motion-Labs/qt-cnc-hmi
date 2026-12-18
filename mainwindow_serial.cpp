#include "mainwindow.h"
#include "./ui_mainwindow.h"

#include  <QSerialPortInfo>
#include <QTextCursor>
#include <QTime>

void MainWindow::refreshPorts()
{
    const QString currentText = ui->comboBoxPort->currentText();

     ui->comboBoxPort->clear();

    const QList<QSerialPortInfo> ports = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &port : ports) {
        ui->comboBoxPort->addItem(port.portName());
     }

    if (!currentText. isEmpty()) {
        const int index = ui->comboBoxPort-> findText(currentText);
        if (index >=  0) {
             ui->comboBoxPort->setCurrentIndex(index);
        }
    }

    if (ui->comboBoxPort->count() > 0) {
         ui->labelPortValue->setText(ui->comboBoxPort->currentText());
    } else {
        ui->labelPortValue->setText("Brak");
    }

    appendLog( "[APP] Odświeżono listę portów");
}

bool MainWindow::openSerialConnection(const QString &portName)
{
    m_txScheduler->clear();
    m_streamer->abort();

    m_serial->setPortName(portName);
    m_serial->setBaudRate(m_serialBaudRate);
    m_serial->setDataBits(QSerialPort::Data8);
    m_serial->setParity(QSerialPort::NoParity);
    m_serial->setStopBits(QSerialPort::OneStop);
    m_serial->setFlowControl(QSerialPort::NoFlowControl);

    if (!m_serial->open(QIODevice::ReadWrite)) {
        return false;
    }

    updateConnectionUi(true);
    m_statusTimer->start();
    requestStatusResync();
    return true;
}

void MainWindow::closeSerialConnection()
{
    m_closingSerial = true;
    m_statusTimer->stop();
    m_txScheduler->clear();
    m_streamer->abort();

    m_jogCommandQueue.clear();
    m_jogSequenceActive = false;
    m_jogWaitingForIdle = false;
    m_jogObservedMotion = false;
    m_jogObservedStatus = false;
    m_pollingBlocked = false;
    if (m_jogModeEnabled) {
        m_jogModeEnabled = false;
        updateJogUi();
    }

    if (m_serial->isOpen()) {
        m_serial->close();
    }

    m_closingSerial = false;
    updateConnectionUi(false);
}

void MainWindow::requestStatusResync()
{
    sendLine(QStringLiteral("STATUS;"));
    sendLine(QStringLiteral("RTSTATUS;"));
}

void MainWindow::handleUnexpectedDisconnect(const QString &reason)
{
    if (m_closingSerial ||
        m_reconnectMonitor->state() != ConnectionMonitor::State::Connected) {
        return;
    }

    appendLog("[APP] Utrata połączenia: " + reason);
    closeSerialConnection();

    m_reconnectMonitor->onUnexpectedDisconnect();
    if (m_reconnectMonitor->state() == ConnectionMonitor::State::Reconnecting) {
        appendLog("[APP] Automatyczne ponowne łączenie z " + m_reconnectMonitor->portName());
    }
}

void MainWindow::attemptReconnect(const QString &portName)
{
    if (m_serial->isOpen()) {
        m_reconnectMonitor->onReconnectSucceeded();
        return;
    }

    if (openSerialConnection(portName)) {
        m_reconnectMonitor->onReconnectSucceeded();
        appendLog("[APP] Połączono ponownie z " + portName);
    } else {
        m_reconnectMonitor->onReconnectFailed();
        appendLog(QString("[APP] Nie udało się połączyć ponownie z %1 (próba %2), ponawiam za %3 ms")
                      .arg(portName)
                      .arg(m_reconnectMonitor->attemptCount())
                      .arg(m_reconnectMonitor->currentDelayMs()));
    }
}

void MainWindow::connectOrDisconnect()
{
    if  (m_serial->isOpen()) {
        m_reconnectMonitor->onManualDisconnected();
        closeSerialConnection();
        appendLog("[APP] Rozłączono");
        return;
    }

    const  QString portName =  ui->comboBoxPort->currentText( ).trimmed();
    if (portName.isEmpty( )) {
        appendLog( "[APP] Brak wybranego portu");
        return;
    }

    if (!openSerialConnection(portName)) {
        appendLog("[APP] Błąd połączenia: " + m_serial->errorString());
        updateConnectionUi(false);
        return;
    }

    m_reconnectMonitor->onManualConnected(portName);
    appendLog("[APP] Połączono z " + portName);
}

void MainWindow::onSerialError(QSerialPort::SerialPortError error)
{
    if (error == QSerialPort::NoError || m_closingSerial) {
        return;
    }

    switch (error) {
        case QSerialPort::ResourceError:
        case QSerialPort::DeviceNotFoundError:
        case QSerialPort::PermissionError:
        case QSerialPort::ReadError:
        case QSerialPort::WriteError:
            handleUnexpectedDisconnect(m_serial->errorString());
            break;
        default:
            break;
    }
}

void MainWindow::sendManualCommand()
{
     QString line = ui->lineEditManualCommand->text().trimmed();
    if (line.isEmpty()) {
        return;
      }

    if (!line.endsWith(';')) {
         line +=  ';';
    }

    const bool isProtocolCommand =
         line.startsWith("ADD:") ||
        line.startsWith( "GC:") ||
        line.startsWith("FOVR:" )  ||
        line.startsWith("SOVR:") ||
        line == "RUN;" ||
        line == "PAUSE;"  ||
        line  == "RESUME;" ||
        line == "STOP;" ||
        line == "CLEAR;" ||
         line == "STATUS;" ||
        line == "RTSTATUS;" ||
        line  == "LOGS;" ||
        line == "LOGCLR;" ;

    if (!isProtocolCommand) {
          line = "ADD:" + line;
    }

    sendLine(line);

    ui->lineEditManualCommand-> clear() ;
}


void MainWindow::updateStatusPollInterval()
{
    const int streamingInterval = (m_statusPollIntervalMs < 25) ? m_statusPollIntervalMs : 25;
    m_statusTimer->setInterval(m_streamer->isStreaming() ? streamingInterval
                                                         : m_statusPollIntervalMs);
}

void MainWindow::pollStatus()
{
    if ( !m_serial->isOpen() || m_pollingBlocked || !m_txScheduler->isEmpty()) {
        return ;
    }

    static bool sendRt = false;

    sendLine(cnc::nextStatusPollCommand(m_streamer->isStreaming(),
                                        m_streamer->needsRefill(),
                                        sendRt));
}

void MainWindow::onSerialReadyRead( )
{
    m_rxBuffer += m_serial->readAll( );

    while (true ) {
        const int  newlineIndex = m_rxBuffer.indexOf('\n' );
        if ( newlineIndex < 0) {
            break ;
        }

        QByteArray  lineData = m_rxBuffer.left(newlineIndex );
        m_rxBuffer.remove(0, newlineIndex + 1);

        const QString line  = QString::fromUtf8(lineData).trimmed();
        if (line.isEmpty( )) {
              continue;
        }

        appendLog("RX <- " + line );
        handleResponseLine(line);
    }
}


void  MainWindow::sendLine( const QString  &line)
{
     if (!m_serial->isOpen()) {
         appendLog("[APP] Port nie jest otwarty");
        return;
    }

    QString out = line.trimmed();
    if (!out.endsWith("\r\n")) {
        out += "\r\n";
    }

    const QByteArray data = out.toUtf8();
    const qint64 written = m_serial->write(data);
    m_serial->flush();

    if (written != data.size()) {
        appendLog("[APP] Nie wysłano całej komendy");
    }

    appendLog("TX -> " + line.trimmed());
}

void  MainWindow::appendLog(const QString &text )
{
    const QString timestamp = QTime::currentTime().toString("HH:mm:ss.zzz");
    ui->plainTextEditLog-> appendPlainText("[" + timestamp + "] " + text );

    if (m_maxLogLines > 0) {
        while ( ui->plainTextEditLog->document()->blockCount() >  m_maxLogLines) {
            QTextCursor cursor(ui->plainTextEditLog->document());
            cursor.movePosition(QTextCursor::Start);
            cursor.select(QTextCursor::BlockUnderCursor );
            cursor.removeSelectedText();
            cursor.deleteChar();
        }
    }
}
