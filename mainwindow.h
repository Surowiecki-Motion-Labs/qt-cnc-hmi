#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QSerialPort>
#include <QTimer>
#include <QByteArray>
#include  <QStringList>

#include "cncprotocol.h"
#include "cmdscheduler.h"
#include "programstreamer.h"
#include "connectionmonitor.h"
#include "hmitransport.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
 QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit  MainWindow( QWidget *parent= nullptr);
     ~MainWindow() override;

private slots:
    void refreshPorts() ;
    void connectOrDisconnect();
    void sendManualCommand();
    void loadProgramFile();
    void clearProgramText();
    void sendProgram();

    void sendRun();
    void sendPause( );
    void sendResume();
    void sendStop();

    void sendSpindleStart();
    void sendSpindleStop();
    void onSpindleRpmChanged(int value) ;

    void pollStatus();
    void onSerialReadyRead();
    void onSerialError(QSerialPort::SerialPortError error);
    void onFeedOverrideChanged(int value);

    void toggleJogMode();

    void selectJogStep1um() ;
    void selectJogStep10um();
    void selectJogStep100um();
    void selectJogStep1000um();
    void selectJogStep10000um();

    void jogXPlus();
    void  jogXMinus();
    void jogYPlus();
    void jogYMinus();
    void jogZPlus();
    void jogZMinus();
    void openSettingsDialog();

private:
    int calculateEffectiveSpindleRpm(int percent) const;
    int calculateJogFeedForDistanceUm(int distanceUm) const;

    void loadSettings();
    void saveSettings() const;

    void sendLine(const QString &line);
    void appendLog(const QString &text);
    void handleResponseLine(const QString &line);

    void  updateConnectionUi( bool connected);
    void updateProgramStatus(const QString &state,  const QString &count, const  QString  &index);
    void updateRtStatus(const QString &line);
    void updateButtonsForState(const QString &state);
    void updateJogUi();
    void updateStatusPollInterval();
    bool openSerialConnection(const QString &portName);
    void closeSerialConnection();
    void handleUnexpectedDisconnect(const QString &reason);
    void attemptReconnect(const QString &portName);
    void requestStatusResync();

    void  sendFeedOverride(int percent) ;
    void sendPauseCommand();
    void sendResumeCommand();

    void sendSpindleOverridePercent(int percent);
    void syncSpindleBaseFromRt(int rpm);

    void sendJogCommand(int dx_um , int dy_um,  int dz_um);

private:
    Ui::MainWindow *ui;
    HmiTransport *m_transport;
    QTimer *m_statusTimer;
    CommandScheduler *m_txScheduler;
    ProgramStreamer *m_streamer;
    ConnectionMonitor *m_reconnectMonitor;
    QByteArray m_rxBuffer;
    int m_maxLogLines;
    int m_transportBaudRate;
    int m_statusPollIntervalMs;

    QStringList m_programLines;
    bool m_programLoaded ;
    bool m_pollingBlocked;
    bool m_closingSerial;

    int m_initialProgramChunkSize;
    int m_streamChunkSize;
    int m_streamRefillThreshold;
    int m_programAddDelayMs;
    int m_lastFeedOverrideValue;

    QString m_lastProgramState ;
    bool m_lastBusy;

    int m_baseSpindleRpm;
    int m_spindleMinRpm;
    int m_spindleMaxRpm;
    int m_lastSpindleOverrideValue;
    bool m_spindleRunning;

    bool m_jogModeEnabled;
    bool m_jogSequenceActive;
     bool m_jogWaitingForIdle;
    bool m_jogObservedMotion;
    bool m_jogObservedStatus;
    QStringList m_jogCommandQueue;
    int m_jogStepUm;
    int m_jogMaxFeedMmMin;
};

#endif
