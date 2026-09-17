#include "mainwindow.h"
#include  "./ui_mainwindow.h"

void MainWindow::sendFeedOverride(int percent)
{
    if (!m_serial->isOpen()) {
        appendLog("[APP] Port nie jest otwarty");
        return;
    }

    if (percent  <  5) {
        percent = 5;
    }

    if (percent > 150) {
        percent = 150;
    }

    m_pollingBlocked = true;
    sendLine(QString("FOVR:%1;").arg(percent));
    sleepMs(5);
    m_pollingBlocked =  false;
}

void MainWindow::sendPauseCommand()
{
    if (!m_serial->isOpen()) {
        appendLog("[APP] Port nie jest otwarty");
        return; 
    }

    m_pollingBlocked  = true;
    sendLine("PAUSE;");
    sleepMs(5 );
    m_pollingBlocked = false;
}

void MainWindow::sendResumeCommand ()
{
    if (!m_serial->isOpen() ) {
         appendLog("[APP] Port nie jest otwarty");
        return;
    }

    m_pollingBlocked  = true;
    sendLine("RESUME;");
    sleepMs(5);
    m_pollingBlocked = false;
}

void MainWindow::onFeedOverrideChanged( int value)
{
    const int snappedValue = (value == 0) ? 0 :  ( (value / 5) * 5);

    if (snappedValue != value) {
        ui->horizontalSliderFeedOverride->blockSignals(true);
        ui->horizontalSliderFeedOverride->setValue(snappedValue);
        ui->horizontalSliderFeedOverride->blockSignals(false);
    }

    if (m_jogSequenceActive) {
        ui->horizontalSliderFeedOverride->blockSignals( true ) ;
        ui-> horizontalSliderFeedOverride->setValue( m_lastFeedOverrideValue);
        ui->horizontalSliderFeedOverride->blockSignals( false);
        appendLog("[APP] FOVR zablokowany podczas ruchu JOG");
        return;
    }

    if (snappedValue == 0)  {
        ui->labelFeedOverrideValue->setText(" HOLD");
    } else {
        ui->labelFeedOverrideValue->setText(QString("%1% ").arg(snappedValue));
    }

     if (!m_serial->isOpen()) {
        m_lastFeedOverrideValue = snappedValue;
        return;
    }

    if (snappedValue ==  0 &&  m_lastFeedOverrideValue > 0) {
        sendPauseCommand();
        m_lastFeedOverrideValue= 0;
        return;
    }

     if (snappedValue > 0 &&  m_lastFeedOverrideValue == 0) {
        sendFeedOverride(snappedValue);
        sendResumeCommand();
        m_lastFeedOverrideValue = snappedValue;
        return;
    }

    if ( snappedValue > 0) {
        sendFeedOverride(snappedValue);
        m_lastFeedOverrideValue= snappedValue;
        return;
    }

     m_lastFeedOverrideValue  = snappedValue;
}