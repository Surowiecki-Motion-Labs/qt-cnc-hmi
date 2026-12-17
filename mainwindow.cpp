#include "mainwindow.h"
#include "./ui_mainwindow.h"
#include "hmiversion.h"

#include <QAction>
#include <QCoreApplication>
#include <QElapsedTimer>

void MainWindow::sleepMs( int ms)
{
    QElapsedTimer  timer;
     timer.start();

    while (timer.elapsed() <  ms) {
         QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
    }
}

MainWindow::MainWindow( QWidget *parent)
    : QMainWindow(parent)
    , ui(new  Ui::MainWindow)
    , m_serial(new QSerialPort(this))
    , m_statusTimer(new QTimer(this))
    ,  m_maxLogLines(0)
    , m_serialBaudRate(115200)
    , m_statusPollIntervalMs( 100)
    , m_initialProgramChunkSize(32)
    , m_streamChunkSize(16)
    , m_streamRefillThreshold(16)
    , m_programAddDelayMs(8)
    , m_lastFeedOverrideValue(100)
    , m_baseSpindleRpm(12000)
    , m_spindleMinRpm(1000)
    , m_spindleMaxRpm( 24000)
    , m_lastSpindleOverrideValue(100)
    , m_spindleRunning(false)
    , m_lastBusy(false)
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
    m_nextProgramLineToSend = 0;
    m_programStreamingActive = false;
    m_programLoaded = false;
    m_pollingBlocked = false;

    m_lastProgramState = "IDLE";

    loadSettings();
    m_statusTimer->setInterval(m_statusPollIntervalMs);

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

    connect(m_serial, &QSerialPort::readyRead,
            this,  &MainWindow::onSerialReadyRead);
    connect(m_statusTimer, &QTimer::timeout,
            this, &MainWindow::pollStatus);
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
    if (m_serial->isOpen()) {
         m_serial->close();
    }

    delete ui;
}
