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

void MainWindow::connectOrDisconnect()
{
    if  (m_serial->isOpen()) {
        m_statusTimer->stop( ) ;
        m_txScheduler->clear();
        m_streamer->abort();
        m_serial->close();
         updateConnectionUi(false) ;
        appendLog("[APP] Rozłączono");
        return;
    }

    const  QString portName =  ui->comboBoxPort->currentText( ).trimmed();
    if (portName.isEmpty( )) {
        appendLog( "[APP] Brak wybranego portu");
        return;
    }

    m_serial-> setPortName(portName) ;
    m_serial->setBaudRate(m_serialBaudRate);
    m_serial->setDataBits( QSerialPort::Data8) ;
    m_serial->setParity(QSerialPort::NoParity);
    m_serial->setStopBits(QSerialPort::OneStop );
    m_serial-> setFlowControl(QSerialPort::NoFlowControl) ;

    if ( !m_serial->open(QIODevice::ReadWrite)) {
         appendLog("[APP] Błąd połączenia: " + m_serial->errorString());
        updateConnectionUi(false);
        return ;
    }

     updateConnectionUi(true) ;
     appendLog("[APP] Połączono z " + portName);
     m_statusTimer->start( );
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
