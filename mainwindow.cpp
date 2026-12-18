#include "mainwindow.h"
#include "./ui_mainwindow.h"
#include "cmdscheduler.h"
#include "hmiversion.h"

#include <QAction>

MainWindow::MainWindow( QWidget *parent)
    : QMainWindow(parent)
    , ui(new  Ui::MainWindow)
    , m_transport(new HmiTransport(this))
    , m_statusTimer(new QTimer(this))
    , m_txScheduler(new CommandScheduler(this))
    , m_streamer(new ProgramStreamer(this))
    , m_reconnectMonitor(new ConnectionMonitor(this))
    ,  m_maxLogLines(0)
    , m_transportBaudRate(115200)
    , m_statusPollIntervalMs( 100)
    , m_initialProgramChunkSize(32)
    , m_streamChunkSize(32)
    , m_streamRefillThreshold(1)
    , m_programAddDelayMs(2)
    , m_lastFeedOverrideValue(100)
    , m_lastBusy(false)
    , m_baseSpindleRpm(12000)
    , m_spindleMinRpm(1000)
    , m_spindleMaxRpm( 24000)
    , m_lastSpindleOverrideValue(100)
    , m_spindleRunning(false)
    , m_jogModeEnabled(false)
    ,  m_jogSequenceActive(false)
    , m_jogWaitingForIdle(false)
    , m_jogObservedMotion(false)
    , m_jogObservedStatus( false)
    , m_jogStepUm(1000)
    , m_jogMaxFeedMmMin(100)
{ 
    ui->setupUi(this);
    setWindowTitle(windowTitle() + QStringLiteral(" v") + QStringLiteral(HMI_VERSION_STRING));
    appendLog(QStringLiteral("[APP] SML CNC HMI v") + QStringLiteral(HMI_VERSION_STRING));

    m_programLines.clear();
    m_programLoaded = false;
    m_pollingBlocked = false;
    m_closingSerial = false;

    m_lastProgramState = "IDLE";

    loadSettings();
    m_streamer->configure(32,
                          m_initialProgramChunkSize,
                          m_streamChunkSize,
                          m_streamRefillThreshold,
                          m_programAddDelayMs);
    updateStatusPollInterval();

    ui->horizontalSliderFeedOverride->setMinimum(0);
    ui->horizontalSliderFeedOverride->setMaximum(150);
    ui->horizontalSliderFeedOverride->setSingleStep(10);
    ui->horizontalSliderFeedOverride->setPageStep(5);
    ui->horizontalSliderFeedOverride->setTickInterval(5);
    ui->horizontalSliderFeedOverride->setValue(100);
    ui->labelFeedOverrideValue->setText("100%");
    ui->horizontalSliderFeedOverride->setEnabled(false);

    ui->horizontalSliderSpindleRpm->setMinimum(50);
    ui->horizontalSliderSpindleRpm->setMaximum(150);
    ui->horizontalSliderSpindleRpm->setSingleStep(5);
    ui->horizontalSliderSpindleRpm->setPageStep(5);
    ui->horizontalSliderSpindleRpm->setTickInterval(5);
    ui->horizontalSliderSpindleRpm->setValue(100);
    ui->labelSpindleRpmValue->setText(
        QString("100% | %1 RPM").arg(calculateEffectiveSpindleRpm(100))
        );
    ui->horizontalSliderSpindleRpm->setEnabled(false);

    connect(ui->actionSettings, &QAction::triggered,
            this, &MainWindow::openSettingsDialog);

    connect(ui->horizontalSliderSpindleRpm, &QSlider::valueChanged,
            this, &MainWindow::onSpindleRpmChanged);

    connect(ui->pushButtonSpindleStart, &QPushButton::clicked,
            this, &MainWindow::sendSpindleStart);

    connect(ui->pushButtonSpindleStop, &QPushButton::clicked,
            this, &MainWindow::sendSpindleStop);

    connect(ui->pushButtonRefreshPorts, &QPushButton::clicked,
            this, &MainWindow::refreshPorts);
    connect(ui->pushButtonConnect, &QPushButton::clicked,
            this, &MainWindow::connectOrDisconnect);
    connect(ui->pushButtonSendManual, &QPushButton::clicked,
            this, &MainWindow::sendManualCommand);
    connect(ui->pushButtonLoadFile, &QPushButton::clicked,
            this, &MainWindow::loadProgramFile);
    connect(ui->pushButtonClearProgramText, &QPushButton::clicked,
            this, &MainWindow::clearProgramText);
    connect(ui->pushButtonSendProgram, &QPushButton::clicked,
            this, &MainWindow::sendProgram);

    connect(ui->pushButtonRun, &QPushButton::clicked,
            this,&MainWindow::sendRun);
    connect(ui->pushButtonPause, &QPushButton::clicked,
            this,  &MainWindow::sendPause);
    connect(ui->pushButtonResume, &QPushButton::clicked,
            this, &MainWindow::sendResume);
    connect(ui->pushButtonStop, &QPushButton::clicked,
            this, &MainWindow::sendStop);
    connect(ui->pushButtonJog, &QPushButton::clicked,
            this, &MainWindow::toggleJogMode);

    connect(m_transport, &HmiTransport::readyRead,
            this,  &MainWindow::onSerialReadyRead);
    connect(m_transport, &HmiTransport::errorOccurred,
            this, &MainWindow::onSerialError);
    connect(m_reconnectMonitor, &ConnectionMonitor::reconnectRequested,
            this, &MainWindow::attemptReconnect);
    connect(m_statusTimer, &QTimer::timeout,
            this, &MainWindow::pollStatus);
    connect(m_txScheduler, &CommandScheduler::commandReady,
            this, [this](const QString &line) { sendLine(line); });
    connect(m_streamer, &ProgramStreamer::commandReady,
            this, [this](const QString &line, int delayAfterMs) {
                m_txScheduler->enqueue(line, delayAfterMs);
            });
    connect(m_streamer, &ProgramStreamer::logMessage,
            this, [this](const QString &message) { appendLog(message); });
    connect(m_streamer, &ProgramStreamer::streamingChanged,
            this, [this](bool) { updateStatusPollInterval(); });
    connect(m_streamer, &ProgramStreamer::finished,
            this, [this]() { updateButtonsForState(m_lastProgramState); });
    connect(ui->horizontalSliderFeedOverride, &QSlider::valueChanged,
            this, &MainWindow::onFeedOverrideChanged);

    connect(ui->pushButton0_001mm, &QPushButton::clicked,
            this,&MainWindow::selectJogStep1um);
    connect(ui->pushButton0_01mm, &QPushButton::clicked,
            this, &MainWindow::selectJogStep10um);
    connect(ui->pushButton0_1mm, &QPushButton::clicked,
            this, &MainWindow::selectJogStep100um);
    connect(ui->pushButton_1mm, &QPushButton::clicked,
            this, &MainWindow::selectJogStep1000um);
    connect(ui->pushButton10mm, &QPushButton::clicked,
            this, &MainWindow::selectJogStep10000um);


    connect( ui->pushButtonXplus, &QPushButton::clicked,
            this, &MainWindow::jogXPlus);
    connect(ui->pushButtonXminus, &QPushButton::clicked,
            this, &MainWindow::jogXMinus);

    connect(ui->pushButtonYplus, &QPushButton::clicked,
            this, &MainWindow::jogYPlus);
    connect(ui->pushButtonYminus, &QPushButton::clicked,
            this, &MainWindow::jogYMinus);

    connect(ui->pushButtonZplus, &QPushButton::clicked,
            this, &MainWindow::jogZPlus);
    connect( ui->pushButtonZminus, &QPushButton::clicked,
            this, &MainWindow::jogZMinus);



    ui->plainTextEditLog->setReadOnly(true);
    ui->labelProgramNameValue->setText("brak");
 
    ui-> horizontalSliderSpindleRpm->setEnabled(false);
    ui->pushButtonSpindleStart->setEnabled(false);
    ui->pushButtonSpindleStop->setEnabled(false);
    updateJogUi() ;
    updateConnectionUi(false);
    refreshPorts( );
    ui->horizontalSliderFeedOverride-> setEnabled(false);
}

MainWindow::~MainWindow()
{
    if (m_transport->isOpen()) {
         m_transport->close();
    }

    delete ui;
}
