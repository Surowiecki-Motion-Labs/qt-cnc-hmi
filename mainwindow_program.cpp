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

    m_txScheduler->clear();
    m_programStreamingActive = false;
    m_nextProgramLineToSend = 0;

    m_txScheduler->enqueue(QStringLiteral("CLEAR;"), 20);

    int queued = 0;
    while (m_nextProgramLineToSend < m_programLines.size() &&
           queued < m_initialProgramChunkSize)
    {
        m_txScheduler->enqueue("ADD:" + m_programLines[m_nextProgramLineToSend],
                               m_programAddDelayMs);
        m_nextProgramLineToSend++;
        queued++;
    }

    appendLog("[APP]  Załadowano pierwszą porcję programu: " + QString::number(queued) + " linii");
    appendLog("[APP] Pozostało do późniejszego dosłania: " +
              QString::number(m_programLines.size() - m_nextProgramLineToSend));
}

void MainWindow::sendRun()
{
    if (!m_serial->isOpen()) {
        appendLog("[APP] Port nie jest otwarty");
        return;
    }

    sendLine("RUN;");

    if (m_programLoaded) {
        m_programStreamingActive = true;
    }
}

void MainWindow::sendPause()
{
    if (!m_serial->isOpen()) {
        appendLog("[APP] Port nie jest otwarty");
        return;
    }

    sendLine("PAUSE;");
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

    sendLine("RESUME;");
}

void MainWindow::sendStop()
{
    m_txScheduler->clear();
    sendLine("STOP;");

    m_programStreamingActive = false;
    m_spindleRunning = false;
    m_lastBusy = false;
    m_lastProgramState = "IDLE";
}
