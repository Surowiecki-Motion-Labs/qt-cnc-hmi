#include "mainwindow.h"
#include "./ui_mainwindow.h"

static int absInt( int value)
{
    return (value < 0) ? -value : value;
}

int MainWindow::calculateJogFeedForDistanceUm( int distanceUm) const
{
    int feedMmMin;

    if (distanceUm < 1 ) {
        distanceUm = 1;
    }

    feedMmMin =  (distanceUm * 60) /  100;

    if (feedMmMin < 1) {
        feedMmMin = 1;
    }

    if ( feedMmMin >  m_jogMaxFeedMmMin) {
        feedMmMin = m_jogMaxFeedMmMin;
    }

    return feedMmMin;
}

void MainWindow::toggleJogMode()
{
    if (!m_serial->isOpen ()) {
        appendLog("[APP] Port nie jest otwarty");
        return;
    }

    if (m_lastProgramState != "IDLE" || m_lastBusy) {
        appendLog("[APP] Tryb JOG można włączyć tylko w stanie IDLE");
        return;
    }

    m_jogModeEnabled = !m_jogModeEnabled;

    if  (m_jogModeEnabled ) {
        appendLog("[APP] Włączono tryb JOG");
    } else {
        appendLog("[APP] Wyłączono tryb JOG");
    }

    updateJogUi();
    updateButtonsForState ( m_lastProgramState);
}

void MainWindow::updateJogUi()
{
    if (m_jogModeEnabled) {
        ui->pushButtonJog-> setText( " JOG ON");
    } else {
          ui->pushButtonJog->setText("JOG");
    } 

    const QString activeStyle =   "background-color: rgb(180, 220, 180);";
    const QString normalStyle = " ";

     ui->pushButton0_001mm-> setStyleSheet( m_jogStepUm == 1 ? activeStyle :  normalStyle);
    ui->pushButton0_01mm->setStyleSheet(m_jogStepUm == 10 ? activeStyle :  normalStyle);
    ui->pushButton0_1mm-> setStyleSheet(m_jogStepUm == 100 ? activeStyle :  normalStyle);
     ui->pushButton_1mm->setStyleSheet ( m_jogStepUm == 1000  ? activeStyle  : normalStyle);
    ui->pushButton10mm->setStyleSheet(m_jogStepUm == 10000 ? activeStyle :  normalStyle);
}

void MainWindow::selectJogStep1um()
{
    m_jogStepUm = 1;
    updateJogUi();
    appendLog("[APP] Ustawiono krok JOG: 0.001 mm");
}

void MainWindow::selectJogStep10um()
{
    m_jogStepUm = 10;
    updateJogUi();
    appendLog("[APP] Ustawiono krok JOG: 0.01 mm");
}

void MainWindow::selectJogStep100um()
{
    m_jogStepUm = 100;
    updateJogUi();
    appendLog("[APP] Ustawiono krok JOG: 0.1 mm");
}

void MainWindow::selectJogStep1000um()
{
    m_jogStepUm = 1000;
    updateJogUi();
    appendLog("[APP] Ustawiono krok JOG: 1 mm");
}

void MainWindow::selectJogStep10000um()
{
    m_jogStepUm = 10000;
    updateJogUi();
    appendLog("[APP] Ustawiono krok JOG: 10 mm");
}

void MainWindow::sendJogCommand(int dx_um, int dy_um, int dz_um)
{
    int distance_um;
    int jog_feed_mm_min;

    if (!m_serial->isOpen()) {
        appendLog("[APP] Port nie jest otwarty");
        return;
    }

    if (m_jogSequenceActive) {
        appendLog("[APP] JOG jeszcze trwa - czekam na koniec poprzedniego ruchu");
        return;
    }

    if (!m_jogModeEnabled) {
        appendLog("[APP] Tryb JOG nie jest aktywny");
        return;
    }

    if (m_lastProgramState != "IDLE" || m_lastBusy) {
        appendLog("[APP] JOG jest dostępny tylko w stanie IDLE");
        return;
    }

    if (dx_um == 0 && dy_um == 0 && dz_um == 0) {
        return;
    }

    distance_um = absInt(dx_um);
    if (absInt(dy_um) > distance_um) {
        distance_um = absInt(dy_um);
    }
    if (absInt(dz_um) > distance_um) {
        distance_um = absInt(dz_um);
    }

    jog_feed_mm_min = calculateJogFeedForDistanceUm(distance_um);

    if (m_lastFeedOverrideValue <= 0) {
        appendLog("[APP] JOG zablokowany: FOVR jest w HOLD");
        return;
    }

    jog_feed_mm_min = (jog_feed_mm_min * 100 + (m_lastFeedOverrideValue / 2)) /
                      m_lastFeedOverrideValue;

    if (jog_feed_mm_min < 1) {
        jog_feed_mm_min = 1;
    }

    QString motionCmd = "ADD:G1";

    if (dx_um != 0) {
        motionCmd += QString(" X%1").arg(dx_um);
    }

    if (dy_um != 0) {
        motionCmd += QString(" Y%1").arg(dy_um);
    }

    if (dz_um != 0) {
        motionCmd += QString(" Z%1").arg(dz_um);
    }

    motionCmd += QString(" F%1;").arg(jog_feed_mm_min);

    m_programStreamingActive = false;
    m_nextProgramLineToSend = 0;

    m_pollingBlocked = true;
    m_statusTimer->stop();

    m_jogCommandQueue.clear();
    m_jogCommandQueue << "ADD:G91;" << motionCmd << "ADD:G90;" << "RUN;";

    m_jogSequenceActive = true;
    m_jogWaitingForIdle = false;
    m_jogObservedMotion = false;
    m_jogObservedStatus = false;

    ui->groupBoxStepJog->setEnabled(false);
    ui->groupBoxDirJog->setEnabled(false);
    ui->horizontalSliderFeedOverride->setEnabled(false);

    sendLine("CLEAR;");
}

void MainWindow::jogXPlus()
{
    sendJogCommand(+m_jogStepUm, 0, 0);
}

void MainWindow::jogXMinus()
{
    sendJogCommand(-m_jogStepUm, 0, 0);
}

void MainWindow::jogYPlus()
{
    sendJogCommand(0, +m_jogStepUm, 0);
}

void MainWindow::jogYMinus()
{
    sendJogCommand(0, -m_jogStepUm, 0);
}

void MainWindow::jogZPlus()
{
    sendJogCommand(0, 0, +m_jogStepUm);
}

void MainWindow::jogZMinus()
{
    sendJogCommand(0, 0, -m_jogStepUm);
}
