#include "mainwindow.h"
 #include "./ui_mainwindow.h"

void MainWindow::sendSpindleRpm( int rpm)
{
    if ( !m_serial->isOpen()) {
         appendLog("[APP] Port nie jest otwarty" );
        return;
    }

    if (rpm > m_spindleMaxRpm) {
        rpm = m_spindleMaxRpm ;
    }

    if (rpm < m_spindleMinRpm) {
         rpm = m_spindleMinRpm;
    }

    m_pollingBlocked = true;
    sendLine(QString("GC:S%1;").arg(rpm));
    sleepMs(5);
     m_pollingBlocked  = false ;
}

void MainWindow::sendSpindleStart( )
{
    if (!m_serial->isOpen()) {
        appendLog("[APP] Port nie jest otwarty");
        return;
    }

     m_pollingBlocked = true ;

    sendLine(QString("GC:S%1;").arg(m_baseSpindleRpm)) ;
    sleepMs(5);

    sendLine(QString("SOVR:%1;").arg(m_lastSpindleOverrideValue));
     sleepMs(5);

    sendLine("GC:M3;") ;
    sleepMs(5);

    m_pollingBlocked = false ;
}

void MainWindow::sendSpindleStop()
{
     if (!m_serial->isOpen( ) ) {
        appendLog("[APP] Port nie jest otwarty");
        return;
    }

     m_pollingBlocked = true;

    if (m_lastProgramState == "RUNNING") {
        sendLine("PAUSE;");
        sleepMs(20);
    }

    sendLine("GC:M5;") ;
     sleepMs(10 );

    m_pollingBlocked = false;
}

int MainWindow::calculateEffectiveSpindleRpm(int percent)  const
{
    int rpm = (m_baseSpindleRpm *  percent) / 100 ;

    if (rpm > m_spindleMaxRpm) {
        rpm = m_spindleMaxRpm;
    }

     if (rpm > 0 && rpm < m_spindleMinRpm) {
        rpm = m_spindleMinRpm;
    }

    return rpm;
}

void MainWindow::sendSpindleOverridePercent ( int percent)
{
     if (!m_serial->isOpen()) {
        appendLog("[APP] Port nie jest otwarty") ;
        return;
     }

    if (percent < 50 ) {
        percent = 50;
    }

      if (percent > 150) {
        percent = 150;
    }

    m_pollingBlocked = true;
    sendLine(QString("SOVR:%1;").arg(percent)) ;
     sleepMs(5);
    m_pollingBlocked = false ;
}

void MainWindow::syncSpindleBaseFromRt(int rpm)
{
    if (rpm <= 0 ) {
        return;
    }

    if (rpm > m_spindleMaxRpm) {
        rpm = m_spindleMaxRpm;
    }

     if (rpm < m_spindleMinRpm) {
        rpm = m_spindleMinRpm;
    }

    m_baseSpindleRpm = rpm ;
}

void  MainWindow::onSpindleRpmChanged(int value )
{
     const  int snappedValue = (value / 5)  * 5;

     if (snappedValue != value) {
        ui->horizontalSliderSpindleRpm->blockSignals(true);
        ui->horizontalSliderSpindleRpm->setValue(snappedValue);
        ui->horizontalSliderSpindleRpm-> blockSignals(false);
    }

    m_lastSpindleOverrideValue = snappedValue;

     ui->labelSpindleRpmValue->setText (
        QString("%1% | %2 RPM")
            .arg(snappedValue)
            .arg(calculateEffectiveSpindleRpm(snappedValue))
        );

    if (!m_serial->isOpen( ) ) {
        return;
    }

     if (!m_spindleRunning) {
        return;
    }

     sendSpindleOverridePercent(snappedValue) ;
}
