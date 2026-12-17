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

    sendLine(QString("GC:S%1;").arg(rpm));
}

void MainWindow::sendSpindleStart( )
{
    if (!m_serial->isOpen()) {
        appendLog("[APP] Port nie jest otwarty");
        return;
    }

    m_txScheduler->enqueue(QString("GC:S%1;").arg(m_baseSpindleRpm), 5);
    m_txScheduler->enqueue(QString("SOVR:%1;").arg(m_lastSpindleOverrideValue), 5);
    m_txScheduler->enqueue(QStringLiteral("GC:M3;"), 0);
}

void MainWindow::sendSpindleStop()
{
     if (!m_serial->isOpen( ) ) {
        appendLog("[APP] Port nie jest otwarty");
        return;
    }

    if (m_lastProgramState == "RUNNING") {
        m_txScheduler->enqueue(QStringLiteral("PAUSE;"), 20);
    }

    m_txScheduler->enqueue(QStringLiteral("GC:M5;"), 0);
}

int MainWindow::calculateEffectiveSpindleRpm(int percent)  const
{
    return cnc::effectiveSpindleRpm(m_baseSpindleRpm, percent, m_spindleMinRpm, m_spindleMaxRpm);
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

    sendLine(QString("SOVR:%1;").arg(percent));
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
