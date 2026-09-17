#include "mainwindow.h"
#include "./ui_mainwindow.h"

static  bool isJogProgramAck(const  QString &line )
{
     return line.startsWith("OK:CLEAR") ||
           line.startsWith("OK:ADD") ||
            line.startsWith("OK:RUN");
}

void MainWindow::handleResponseLine(const QString  &line)
{
    if (m_jogSequenceActive && ( line.startsWith("OK:") || line.startsWith("ERR:"))) {
        if (line.startsWith("OK:" )  &&  !isJogProgramAck(line)) {
              return;
        }

        if ( line.startsWith("ERR:")) {
             appendLog("[APP] Przerwano JOG: " + line);
 
             m_jogCommandQueue.clear();
            m_jogSequenceActive = false;
             m_jogWaitingForIdle = false;
            m_jogObservedMotion = false;
            m_jogObservedStatus = false;
            m_pollingBlocked = false;

            if (!m_statusTimer->isActive( )) {
                 m_statusTimer->start();
            }

            updateButtonsForState(m_lastProgramState );
            return;
        }

        if (!m_jogCommandQueue.isEmpty( )) {
            sendLine(m_jogCommandQueue.takeFirst() );
            return;
        }

         m_jogWaitingForIdle  = true;
         m_jogObservedMotion = false;
         m_jogObservedStatus = false;
         m_pollingBlocked = false;

        if (!m_statusTimer->isActive( )) {
            m_statusTimer->start();
         }
        return;
    }

    if (line.startsWith("STATUS:" ) ) {
        const QString payload = line.mid(QString("STATUS:" ).length()).trimmed();
        const QString state = payload.section(' ', 0, 0).trimmed();
        m_lastProgramState = state;

        QString count;
         QString index;
        QString freeSlots;

        const QStringList parts = payload.split( ' ', Qt::SkipEmptyParts);
        for (const QString &part : parts) {
            if (part.startsWith("COUNT=")) {
                count = part.mid(QString( "COUNT=").length());
            } else if (part.startsWith("INDEX=")) {
                index =  part.mid(QString("INDEX=").length());
            } else if (part.startsWith("FREE=")) {
                freeSlots = part.mid(QString("FREE=").length());
            }
        }

         updateProgramStatus( state, count, index + (freeSlots.isEmpty() ? "" :  (" | FREE=" + freeSlots)) );
        updateButtonsForState(state);

         if  ( m_jogSequenceActive &&  m_jogWaitingForIdle) {
            m_jogObservedStatus = true;

            if (state == "RUNNING") {
                m_jogObservedMotion = true;
            }

            if (state == "IDLE" &&  !m_lastBusy) {
                appendLog("[APP] JOG zakończony");

                 m_jogCommandQueue.clear();
                 m_jogSequenceActive = false ;
                 m_jogWaitingForIdle = false;
                 m_jogObservedMotion = false;
                 m_jogObservedStatus = false;
                 m_pollingBlocked = false;

                updateButtonsForState(m_lastProgramState);
                return ;
            }
        }

        if (m_programStreamingActive  && !freeSlots.isEmpty( )) {
            bool ok = false;
            const int freeValue = freeSlots.toInt(&ok);

            if (ok && freeValue >= m_streamRefillThreshold && m_nextProgramLineToSend < m_programLines.size()) {
                m_pollingBlocked  = true;

                int sent = 0;
                 while (m_nextProgramLineToSend < m_programLines.size() &&
                       sent < m_streamChunkSize &&
                       sent < freeValue)
                {
                        sendLine("ADD:" + m_programLines[m_nextProgramLineToSend]);
                    m_nextProgramLineToSend++;
                     sent++;
                    sleepMs(m_programAddDelayMs);
                }

                m_pollingBlocked = false;

                if (sent > 0) {
                    if (state == "IDLE" && !m_lastBusy) {
                        sleepMs(10);
                        sendLine("RUN;");
                        appendLog("[APP] Wznowiono streaming po opróżnieniu bufora STM32");
                    }
                    appendLog("[APP] Dosłano kolejną porcję: " + QString::number(sent) + " linii");
                }
              }
        }

         return;
    }

    if ( line.startsWith("RTSTATUS:") )   {
        updateRtStatus(line);

        if (m_jogSequenceActive && m_jogWaitingForIdle)  {
            if (m_lastBusy ) {
                 m_jogObservedMotion = true;
            }

             if (!m_lastBusy &&
                m_lastProgramState  == "IDLE" &&
                (m_jogObservedMotion ||  m_jogObservedStatus))
            {
                appendLog("[APP] JOG zakończony");

                 m_jogCommandQueue.clear( );
                 m_jogSequenceActive = false ;
                 m_jogWaitingForIdle = false ;
                  m_jogObservedMotion = false;
                 m_jogObservedStatus = false;
                  m_pollingBlocked = false;

                 updateButtonsForState(m_lastProgramState);
            }
        }

        return;
    }
}

void  MainWindow::updateConnectionUi( bool connected)
{
     if ( connected) {
        ui->labelConnectionStatusValue-> setText("Połączono");
         ui->pushButtonConnect->setText("Rozłącz");
        ui->labelPortValue->setText(m_serial->portName());

        ui->horizontalSliderFeedOverride->setEnabled(true);
        ui->horizontalSliderSpindleRpm->setEnabled(true);

        if (ui->horizontalSliderFeedOverride->value() == 0) {
            ui->labelFeedOverrideValue->setText("HOLD");
        } else {
            ui->labelFeedOverrideValue->setText(
                QString("%1%").arg(ui->horizontalSliderFeedOverride->value( ))
                );
         }

        m_lastFeedOverrideValue = ui->horizontalSliderFeedOverride->value() ;
        if (m_lastFeedOverrideValue > 0 ) {
            sendFeedOverride(m_lastFeedOverrideValue);
        }

        m_lastSpindleOverrideValue = ui->horizontalSliderSpindleRpm->value( );
         ui->labelSpindleRpmValue->setText(
             QString("%1% | %2 RPM")
                .arg(m_lastSpindleOverrideValue)
                .arg(calculateEffectiveSpindleRpm(m_lastSpindleOverrideValue))
             );

         m_spindleRunning = false;
         m_lastBusy = false ;
         m_lastProgramState =  "IDLE";

         ui->pushButtonSpindleStart->setEnabled(true);
         ui->pushButtonSpindleStop->setEnabled(false);

        updateButtonsForState("IDLE" );
     } else {
        ui->labelConnectionStatusValue->setText("Rozłączono");
        ui->pushButtonConnect->setText("Połącz");

        if (ui->comboBoxPort->count() > 0 ) {
            ui->labelPortValue->setText(ui->comboBoxPort->currentText());
        }  else {
            ui->labelPortValue->setText ("Brak" );
        }

         ui->pushButtonLoadFile->setEnabled(false);
        ui->pushButtonClearProgramText->setEnabled(false);
        ui->pushButtonSendProgram->setEnabled(false);

        ui->pushButtonRun->setEnabled (false);
        ui->pushButtonPause->setEnabled(false);
         ui->pushButtonResume->setEnabled(false);
        ui->pushButtonStop->setEnabled( false);

        ui->pushButtonSendManual->setEnabled(false);
        ui->lineEditManualCommand->setEnabled(false);

        ui->pushButtonRefreshPorts->setEnabled( true);
        ui->comboBoxPort->setEnabled(true);

        ui->horizontalSliderFeedOverride->setEnabled(false);
        ui->horizontalSliderSpindleRpm->setEnabled(false);
        ui->pushButtonSpindleStart->setEnabled(false );
        ui->pushButtonSpindleStop->setEnabled(false);

        if (ui->horizontalSliderFeedOverride->value() == 0) {
            ui->labelFeedOverrideValue-> setText("HOLD");
        } else {
            ui->labelFeedOverrideValue->setText(
                QString("%1%").arg(ui->horizontalSliderFeedOverride->value())
                );
        }
  
        m_lastSpindleOverrideValue = ui->horizontalSliderSpindleRpm->value();
        ui->labelSpindleRpmValue->setText (
            QString( "%1% | %2 RPM")
                .arg(m_lastSpindleOverrideValue)
                .arg(calculateEffectiveSpindleRpm(m_lastSpindleOverrideValue))
            );

        m_spindleRunning = false;
        m_lastBusy = false ;
         m_lastProgramState = "IDLE" ;
    }
}

void  MainWindow::updateProgramStatus(const  QString &state, const QString &count, const QString &index)
{
    QString statusText = state;

    if ( !count.isEmpty() || !index.isEmpty()) {
        statusText += " | COUNT=" + count + " | INDEX=" + index ;
    }

    ui->statusbar->showMessage(statusText);
} 

void MainWindow::updateButtonsForState(const QString &state)
{
    const bool connected = m_serial->isOpen();

     const bool motionActive = m_lastBusy;
    const bool logicalRunning = (state == "RUNNING");
    const bool logicalPaused  = (state == "PAUSED");
    const bool logicalIdle    = (state == "IDLE");

    const bool jogAllowedBase =
        connected  &&
        logicalIdle &&
        !motionActive &&
         !m_jogSequenceActive;

    const bool jogMotionAllowed =
         connected &&
        m_jogModeEnabled &&
        logicalIdle &&
        !motionActive &&
        !m_jogSequenceActive;

    ui->pushButtonJog->setEnabled(jogAllowedBase);
    ui->horizontalSliderFeedOverride->setEnabled(connected && !m_jogSequenceActive);
 
    if (m_jogModeEnabled) {
          ui->pushButtonLoadFile->setEnabled(false);
        ui->pushButtonClearProgramText->setEnabled(false);
        ui->pushButtonSendProgram->setEnabled(false);

        ui->pushButtonRun->setEnabled( false);
        ui->pushButtonPause->setEnabled(false);
        ui->pushButtonResume->setEnabled(false);
        ui->pushButtonStop->setEnabled(false);

        ui->pushButtonSendManual-> setEnabled( false);
         ui->lineEditManualCommand->setEnabled(false);

        ui->pushButtonRefreshPorts->setEnabled(false);
        ui->comboBoxPort->setEnabled(false);

        ui->horizontalSliderSpindleRpm->setEnabled(false );
        ui->pushButtonSpindleStart->setEnabled(false);
        ui->pushButtonSpindleStop->setEnabled(false);

        ui->groupBoxStepJog->setEnabled( jogMotionAllowed);
        ui->groupBoxDirJog->setEnabled(jogMotionAllowed);
         return;
    }

    ui->groupBoxStepJog->setEnabled(false );
    ui->groupBoxDirJog->setEnabled(false);

    ui->pushButtonLoadFile->setEnabled (connected && logicalIdle && !motionActive);
    ui->pushButtonClearProgramText->setEnabled(connected && logicalIdle &&  !motionActive);
    ui->pushButtonSendProgram->setEnabled(connected && logicalIdle && !motionActive && m_programLoaded);

    ui->pushButtonRun->setEnabled(connected && logicalIdle &&  !motionActive && m_programLoaded);

    ui->pushButtonPause-> setEnabled (
        connected &&
        (logicalRunning || motionActive)
        );

    ui->pushButtonStop->setEnabled(
        connected &&
        ( logicalRunning ||  logicalPaused || motionActive)
        );

    ui->pushButtonResume->setEnabled(
        connected &&
         logicalPaused &&
        m_spindleRunning
        );

    ui->pushButtonSendManual->setEnabled(connected);
    ui->lineEditManualCommand->setEnabled(connected);

     ui->pushButtonRefreshPorts->setEnabled(!connected);
    ui->comboBoxPort->setEnabled(!connected);

    const bool spindleManualAllowed  =
        connected && (logicalIdle || logicalPaused);

    ui->horizontalSliderSpindleRpm->setEnabled(spindleManualAllowed);

    ui->pushButtonSpindleStart->setEnabled(
         spindleManualAllowed  && !m_spindleRunning
        );

     ui->pushButtonSpindleStop->setEnabled(
        spindleManualAllowed &&  m_spindleRunning
        );
} 

 void MainWindow::updateRtStatus(const QString &line)
{
    const QString payload = line.mid(QString("RTSTATUS:").length()).trimmed();
    const QStringList fields = payload.split(';', Qt::SkipEmptyParts);

     int rtSpindleOn = -1 ;
    int rtSpindleBaseRpm = -1;
    int rtSpindleEffectiveRpm =  -1;
     int rtSpindleOverridePercent = -1 ;

    int rtFeedBase = -1;
    int rtFeedEffective = -1;
      int rtFeedOverridePercent = -1 ;
  
    for (const QString &field : fields) { 
        const QString key = field.section('=', 0, 0).trimmed() ;
        const QString value  = field.section('=', 1).trimmed();
 
        if (key == "XU") {
            ui->labelXValue->setText(formatStepsToMmString(value.toLongLong()));
        } else if (key == "YU" ) {
            ui->labelYValue->setText(formatStepsToMmString(value.toLongLong()));
        } else if (key == "ZU") {
              ui->labelZValue->setText(formatStepsToMmString(value.toLongLong()));
        } else if (key == "BUSY" ) {
            ui->labelBusyValue->setText(value);
               m_lastBusy = (value == "1");
         }  else if  (key == "ALARM" ) {
            ui->labelAlarmValue->setText(value);
         } else if (key == "ESTOP") {
             ui->labelEstopValue->setText(value);
        } else if (key == "HX") {
            ui->labelHomedXValue->setText(value );
         }  else if (key == "HY") {
             ui->labelHomedYValue->setText(value);
         } else if (key == "HZ") {
            ui->labelHomedZValue->setText(value);
        } else if (key == "ALL" ) {
             ui->labelAllHomedValue->setText(value);
        } else if  (key == "SPON") {
            rtSpindleOn = value.toInt();
        } else if (key == "SBRPM") {
            rtSpindleBaseRpm = value.toInt();
         } else if  (key == "SERPM") {
            rtSpindleEffectiveRpm = value.toInt( );
        } else if (key == "SOVR") {
             rtSpindleOverridePercent = value.toInt();
        } else if (key == "BF") {
            rtFeedBase = value.toInt( );
        } else if  (key == "EF" ) {
             rtFeedEffective = value.toInt();
        } else if (key == "FOVR") {
            rtFeedOverridePercent = value.toInt();
        }
     }

    if (rtSpindleOn >= 0) {
        m_spindleRunning = ( rtSpindleOn != 0);
    }

    if (rtSpindleBaseRpm > 0) {
         syncSpindleBaseFromRt(rtSpindleBaseRpm );
    }

    if (rtSpindleOverridePercent > 0) {
        m_lastSpindleOverrideValue = rtSpindleOverridePercent;
     }
 
    if (rtFeedOverridePercent >= 0 ) { 
        m_lastFeedOverrideValue = rtFeedOverridePercent;
    }
 
    if (rtFeedOverridePercent == 0) {
        ui->labelFeedOverrideValue->setText(  "HOLD");
    } else if (rtFeedOverridePercent > 0 && rtFeedEffective >= 0) {
        ui->labelFeedOverrideValue->setText(
             QString("%1% | %2")
                .arg(rtFeedOverridePercent)
                .arg(rtFeedEffective )
            );
     } else if (rtFeedOverridePercent > 0) {
        ui->labelFeedOverrideValue->setText(
            QString("%1%").arg(rtFeedOverridePercent)
            );
    }

    if (rtSpindleOverridePercent > 0 &&  rtSpindleEffectiveRpm >= 0) {
        ui->labelSpindleRpmValue->setText(
             QString("%1% | %2 RPM")
                .arg(rtSpindleOverridePercent)
                .arg(rtSpindleEffectiveRpm )
            );
    } else if (rtSpindleEffectiveRpm >= 0) {
        ui->labelSpindleRpmValue->setText(
            QString("%1 RPM").arg(rtSpindleEffectiveRpm)
            );
     } else {
         ui->labelSpindleRpmValue->setText(
            QString ("%1% | %2 RPM")
                .arg(m_lastSpindleOverrideValue)
                .arg(calculateEffectiveSpindleRpm(m_lastSpindleOverrideValue))
            );
    }

    if (rtSpindleOverridePercent >= 0) {
         ui->horizontalSliderSpindleRpm->blockSignals(true);
        ui->horizontalSliderSpindleRpm-> setValue(rtSpindleOverridePercent);
        ui->horizontalSliderSpindleRpm->blockSignals(false);
    }
 
    if  (rtFeedOverridePercent >= 0) {
          ui->horizontalSliderFeedOverride->blockSignals(true);
          ui->horizontalSliderFeedOverride->setValue(rtFeedOverridePercent);
          ui->horizontalSliderFeedOverride-> blockSignals(false);
    }

    Q_UNUSED(rtFeedBase);

     updateButtonsForState(m_lastProgramState );

    if (m_programStreamingActive &&
        m_lastProgramState == "IDLE" &&
        !m_lastBusy &&
        m_nextProgramLineToSend >= m_programLines.size())
    {
         m_programStreamingActive = false;
         appendLog ("[APP] Program zakończony");
    }
}

QString MainWindow::formatStepsToMmString (qint64 value)
{
    const bool negative =  (value < 0);
    qint64 absValue = negative ? -value : value;

    qint64 mm = absValue / 1000;
    qint64  um = absValue % 1000;

    QString text = QString("%1.%2")
                       .arg(mm )
                       .arg(um, 3, 10, QChar('0'));

    if  (negative) {
        text.prepend('-' );
    }

    return text ;
}
