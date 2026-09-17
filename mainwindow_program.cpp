#include "mainwindow.h"
#include "./ui_mainwindow.h"

#include <QFile>
#include <QFileDialog>
#include <QTextStream>

void MainWindow::loadProgramFile( )
{
    const QString path = QFileDialog::getOpenFileName(
         this,
        tr("Wczytaj plik"),
        QString(),
        tr("G-code (*.nc *.gcode *.txt);;Wszystkie pliki (*.*)")
         );

    if (path.isEmpty()) {
        return;
    }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        appendLog( "[APP] Nie udało się otworzyć pliku") ;
         return;
    }

    QTextStream in(&file);
    const QString fileText = in.readAll();

    ui->plainTextEditProgram-> setPlainText(fileText);
    ui->labelProgramNameValue->setText(path.section('/', -1));

    m_programLines.clear();
    const QStringList rawLines = fileText.split('\n', Qt::SkipEmptyParts);

    for (QString line : rawLines) {
        line = line.trimmed();
        if (!line.isEmpty()) {
            m_programLines.append(line);
        }
    }

    m_nextProgramLineToSend  = 0;
    m_programLoaded = !m_programLines.isEmpty();
    m_programStreamingActive = false;

    appendLog("[APP] Wczytano plik: " + path);
    appendLog("[APP] Liczba linii programu: "  + QString::number(m_programLines.size()));
}

void MainWindow::clearProgramText()
{
     ui->plainTextEditProgram->clear();
    ui->labelProgramNameValue->setText("brak");

    m_programLines.clear();
    m_nextProgramLineToSend = 0;
     m_programLoaded = false;
    m_programStreamingActive = false;

    appendLog("[APP] Wyczyszczono edytor programu");
}

void MainWindow::sendProgram()
{
    if (!m_programLoaded) {
        appendLog("[APP] Brak wczytanego programu");
        return;
    }

    m_pollingBlocked = true;
    m_programStreamingActive = false;
    m_nextProgramLineToSend = 0;

    sendLine("CLEAR;");
    sleepMs(20);

    int sent = 0;
    while (m_nextProgramLineToSend < m_programLines.size() &&
           sent < m_initialProgramChunkSize)
    {
        sendLine("ADD:" + m_programLines[m_nextProgramLineToSend]);
        m_nextProgramLineToSend++;
        sent++;
        sleepMs(m_programAddDelayMs);
    }

    m_pollingBlocked = false;

    appendLog("[APP]  Załadowano pierwszą porcję programu: " + QString::number(sent) + " linii");
    appendLog("[APP] Pozostało do późniejszego dosłania: " +
              QString::number(m_programLines.size() - m_nextProgramLineToSend));
}

void MainWindow::sendRun()
{
    if (!m_serial->isOpen()) {
        appendLog("[APP] Port nie jest otwarty");
        return;
    }

     m_pollingBlocked = true;
    sendLine("RUN;");
    sleepMs(20);
    m_pollingBlocked = false;

    if (m_programLoaded) {
        m_programStreamingActive = true;
    }
}

void MainWindow::sendPause()
{
    if (!m_serial->isOpen()) {
         appendLog("[APP] Port nie  jest otwarty");
        return;
    }

    m_pollingBlocked = true;
    sendLine("PAUSE;");
    sleepMs(5);
    m_pollingBlocked = false;
}

void MainWindow::sendResume()
{
    if (!m_serial->isOpen()) {
        appendLog("[APP] Port nie jest otwarty");
        return;
    }

    if (!m_spindleRunning) {
        appendLog("[APP] Przed wznowieniem należy włączyć wrzeciono");
        return;
    }

    m_pollingBlocked =  true ;
    sendLine("RESUME;");  
    sleepMs( 5);
     m_pollingBlocked = false ;
}


void MainWindow::sendStop()
{
    m_pollingBlocked = true;
     sendLine("STOP;");
    sleepMs(5);
    m_pollingBlocked  = false;

     m_programStreamingActive = false;
    m_spindleRunning =  false ;
    m_lastBusy = false;
    m_lastProgramState = "IDLE";
}
