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

    cnc::ProgramStatus programStatus;

    if (cnc::parseProgramStatus(line, programStatus))
    {
        const QString state = programStatus.state;
        m_lastProgramState = state;

        const QString count = (programStatus.count >= 0)
                                  ? QString::number(programStatus.count)
                                  : QString();
        const QString index = (programStatus.index >= 0)
                                  ? QString::number(programStatus.index)
                                  : QString();
        const QString freeSlots = (programStatus.freeSlots >= 0)
                                      ? QString::number(programStatus.freeSlots)
                                      : QString();

        updateProgramStatus(state, count, index + (freeSlots.isEmpty() ? "" : (" | FREE=" + freeSlots)));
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
    cnc::RtStatus rt;

    if (!cnc::parseRtStatus(line, rt))
    {
        return;
    }

    ui->labelXValue->setText(cnc::formatUmAsMm(rt.xUm));
    ui->labelYValue->setText(cnc::formatUmAsMm(rt.yUm));
    ui->labelZValue->setText(cnc::formatUmAsMm(rt.zUm));

    ui->labelBusyValue->setText(QString::number(rt.busy));
    m_lastBusy = (rt.busy != 0);
    ui->labelAlarmValue->setText(QString::number(rt.alarm));
    ui->labelEstopValue->setText(QString::number(rt.estop));
    ui->labelHomedXValue->setText(QString::number(rt.homedX));
    ui->labelHomedYValue->setText(QString::number(rt.homedY));
    ui->labelHomedZValue->setText(QString::number(rt.homedZ));
    ui->labelAllHomedValue->setText(QString::number(rt.allHomed));

    if (rt.hasSpindleOn)
    {
        m_spindleRunning = (rt.spindleOn != 0);
    }

    if (rt.hasSpindleBaseRpm && rt.spindleBaseRpm > 0)
    {
        syncSpindleBaseFromRt(rt.spindleBaseRpm);
    }

    if (rt.hasSpindleOverridePercent && rt.spindleOverridePercent > 0)
    {
        m_lastSpindleOverrideValue = rt.spindleOverridePercent;
    }

    if (rt.hasFeedOverridePercent)
    {
        m_lastFeedOverrideValue = rt.feedOverridePercent;
    }

    if (rt.hasFeedOverridePercent)
    {
        if (rt.feedOverridePercent == 0)
        {
            ui->labelFeedOverrideValue->setText("HOLD");
        }
        else if (rt.hasFeedEffective)
        {
            ui->labelFeedOverrideValue->setText(
                QString("%1% | %2").arg(rt.feedOverridePercent).arg(rt.feedEffective));
        }
        else
        {
            ui->labelFeedOverrideValue->setText(
                QString("%1%").arg(rt.feedOverridePercent));
        }
    }

    if (rt.hasSpindleOverridePercent && rt.hasSpindleEffectiveRpm && rt.spindleOverridePercent > 0)
    {
        ui->labelSpindleRpmValue->setText(
            QString("%1% | %2 RPM").arg(rt.spindleOverridePercent).arg(rt.spindleEffectiveRpm));
    }
    else if (rt.hasSpindleEffectiveRpm)
    {
        ui->labelSpindleRpmValue->setText(QString("%1 RPM").arg(rt.spindleEffectiveRpm));
    }
    else
    {
        ui->labelSpindleRpmValue->setText(
            QString("%1% | %2 RPM")
                .arg(m_lastSpindleOverrideValue)
                .arg(calculateEffectiveSpindleRpm(m_lastSpindleOverrideValue)));
    }

    if (rt.hasSpindleOverridePercent)
    {
        ui->horizontalSliderSpindleRpm->blockSignals(true);
        ui->horizontalSliderSpindleRpm->setValue(rt.spindleOverridePercent);
        ui->horizontalSliderSpindleRpm->blockSignals(false);
    }

    if (rt.hasFeedOverridePercent)
    {
        ui->horizontalSliderFeedOverride->blockSignals(true);
        ui->horizontalSliderFeedOverride->setValue(rt.feedOverridePercent);
        ui->horizontalSliderFeedOverride->blockSignals(false);
    }

    Q_UNUSED(rt.feedBase);

    updateButtonsForState(m_lastProgramState);

    if (m_programStreamingActive &&
        m_lastProgramState == "IDLE" &&
        !m_lastBusy &&
        m_nextProgramLineToSend >= m_programLines.size())
    {
        m_programStreamingActive = false;
        appendLog("[APP] Program zakończony");
    }
}
