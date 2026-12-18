#include "mainwindow.h"
#include "settingsmigration.h"
#include "./ui_mainwindow.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QSettings>
#include <QSpinBox>
#include <QTabWidget>
#include <QVBoxLayout>

static int clampValue(int value, int minValue, int maxValue)
{
     if (value < minValue) {
        return minValue;
    }

    if ( value > maxValue) {
        return maxValue;
    }

      return value;
}

void  MainWindow::loadSettings()
{
     QSettings  settings("CNCController", "HMI" );

    m_transportBaudRate  = settings.value("communication/baudRate", 115200).toInt();
    m_statusPollIntervalMs= settings.value("communication/statusPollIntervalMs", 100).toInt();

    const int settingsVersion = settings.value("app/settingsVersion", 1).toInt();

    StreamSettings streamSettings;
    streamSettings.initialChunkSize = settings.value("program/initialChunkSize", 32).toInt();
    streamSettings.streamChunkSize = settings.value("program/streamChunkSize", 32).toInt();
    streamSettings.streamRefillThreshold = settings.value("program/streamRefillThreshold", 1).toInt();
    streamSettings.addDelayMs = settings.value("program/addDelayMs", 2).toInt();
    streamSettings = migrateLegacyStreamSettings(settingsVersion, streamSettings);

    m_initialProgramChunkSize = streamSettings.initialChunkSize;
    m_streamChunkSize = streamSettings.streamChunkSize;
    m_streamRefillThreshold = streamSettings.streamRefillThreshold;
    m_programAddDelayMs = streamSettings.addDelayMs;

    if (settingsVersion < kCurrentSettingsVersion)
    {
        settings.setValue("app/settingsVersion", kCurrentSettingsVersion);
    }

    m_jogStepUm = settings.value("jog/defaultStepUm", 1000).toInt();
    m_jogMaxFeedMmMin = settings.value("jog/maxFeedMmMin", 100).toInt();

    m_spindleMinRpm =  settings.value("spindle/minRpm", 1000).toInt();
    m_spindleMaxRpm = settings.value("spindle/maxRpm", 24000).toInt();
    m_baseSpindleRpm = settings.value("spindle/baseRpm", 12000).toInt();

    m_maxLogLines =  settings.value("log/maxLines", 0).toInt();

    m_transportBaudRate = clampValue(m_transportBaudRate, 9600, 921600);
    m_statusPollIntervalMs = clampValue(m_statusPollIntervalMs, 20, 5000) ;

    m_initialProgramChunkSize = clampValue(m_initialProgramChunkSize, 1, 32) ; 
    m_streamChunkSize = clampValue(m_streamChunkSize, 1, 32);
    m_streamRefillThreshold = clampValue(m_streamRefillThreshold, 1, 32);
    m_programAddDelayMs = clampValue(m_programAddDelayMs, 0, 100);

    if (m_jogStepUm != 1 && 
        m_jogStepUm !=  10 &&
        m_jogStepUm != 100 &&
        m_jogStepUm !=  1000 &&
        m_jogStepUm != 10000)
    {
         m_jogStepUm = 1000;
    }

    m_jogMaxFeedMmMin =  clampValue(m_jogMaxFeedMmMin, 1, 10000);

    m_spindleMinRpm =  clampValue(m_spindleMinRpm, 1, 100000);
    m_spindleMaxRpm = clampValue(m_spindleMaxRpm, 1,  100000);

    if (m_spindleMinRpm >  m_spindleMaxRpm) {
        const int oldMin  = m_spindleMinRpm;
        m_spindleMinRpm = m_spindleMaxRpm;
        m_spindleMaxRpm = oldMin;
    }

    m_baseSpindleRpm =  clampValue(m_baseSpindleRpm,  m_spindleMinRpm, m_spindleMaxRpm);
    m_maxLogLines =  clampValue(m_maxLogLines, 0, 100000 );
}

void MainWindow::saveSettings() const
{
    QSettings settings("CNCController", "HMI" );

    settings.setValue("app/settingsVersion", kCurrentSettingsVersion);
    settings.setValue("communication/baudRate", m_transportBaudRate);
    settings.setValue( "communication/statusPollIntervalMs", m_statusPollIntervalMs);

    settings.setValue("program/initialChunkSize", m_initialProgramChunkSize);
    settings.setValue("program/streamChunkSize", m_streamChunkSize);
    settings.setValue("program/streamRefillThreshold", m_streamRefillThreshold);
    settings.setValue("program/addDelayMs", m_programAddDelayMs);

    settings.setValue("jog/defaultStepUm", m_jogStepUm);
    settings.setValue("jog/maxFeedMmMin" , m_jogMaxFeedMmMin );

    settings.setValue("spindle/minRpm", m_spindleMinRpm);
    settings.setValue("spindle/maxRpm", m_spindleMaxRpm );
    settings.setValue("spindle/baseRpm" , m_baseSpindleRpm);

    settings.setValue("log/maxLines", m_maxLogLines);
}

void  MainWindow::openSettingsDialog( )
{
    QDialog dialog( this);
    dialog.setWindowTitle("Ustawienia aplikacji");
    dialog.resize(460,  360);

    auto *mainLayout = new QVBoxLayout(&dialog);
    auto *tabs = new QTabWidget(&dialog);

    auto  *communicationPage = new QWidget(tabs) ;
    auto *communicationLayout = new QFormLayout(communicationPage);

    auto *baudRateSpin = new QSpinBox(communicationPage);
    baudRateSpin->setRange(9600, 921600);
    baudRateSpin->setSingleStep(9600);
    baudRateSpin->setValue(m_transportBaudRate) ;
    communicationLayout->addRow("Predkosc portu COM:", baudRateSpin);

    auto *pollIntervalSpin = new QSpinBox(communicationPage) ;
    pollIntervalSpin->setRange( 20, 5000);
    pollIntervalSpin ->setSingleStep(10);
    pollIntervalSpin->setSuffix(" ms");
    pollIntervalSpin->setValue(m_statusPollIntervalMs);
    communicationLayout->addRow("Interwal STATUS/RTSTATUS:", pollIntervalSpin);

    tabs->addTab(communicationPage , "Komunikacja");

    auto *programPage = new QWidget(tabs);
    auto *programLayout = new QFormLayout(programPage) ;

    auto *initialChunkSpin  = new QSpinBox(programPage);
    initialChunkSpin->setRange( 1, 32);
    initialChunkSpin->setValue(m_initialProgramChunkSize);
    programLayout->addRow("Pierwsza porcja programu:", initialChunkSpin );

    auto *streamChunkSpin = new QSpinBox(programPage);
    streamChunkSpin-> setRange(1,  32);
    streamChunkSpin->setValue(m_streamChunkSize);
    programLayout->addRow("Porcja dosylania:", streamChunkSpin);

     auto *refillThresholdSpin = new QSpinBox(programPage);
    refillThresholdSpin->setRange( 1, 32);
    refillThresholdSpin->setValue(m_streamRefillThreshold);
      programLayout->addRow("Prog dosylania FREE:", refillThresholdSpin);

    auto *addDelaySpin = new QSpinBox(programPage);
    addDelaySpin->setRange(0, 100);
    addDelaySpin->setSuffix(" ms");
    addDelaySpin->setValue(m_programAddDelayMs);
    programLayout-> addRow("Przerwa miedzy ADD:", addDelaySpin );

    tabs->addTab(programPage, "Program");

    auto   *jogPage = new QWidget(tabs) ;
    auto *jogLayout = new QFormLayout(jogPage);

    auto *jogStepCombo = new QComboBox(jogPage);
    jogStepCombo->addItem ("0.001 mm", 1) ;
    jogStepCombo-> addItem("0.01 mm", 10);
    jogStepCombo->addItem("0.1 mm", 100);
    jogStepCombo->addItem("1 mm", 1000);
     jogStepCombo-> addItem("10 mm", 10000);
    const int  jogStepIndex = jogStepCombo->findData(m_jogStepUm );
    jogStepCombo->setCurrentIndex(jogStepIndex >= 0 ? jogStepIndex : 3);
    jogLayout-> addRow("Domyslny krok JOG:", jogStepCombo) ;

    auto *jogMaxFeedSpin = new QSpinBox(jogPage);
    jogMaxFeedSpin ->setRange(1, 10000);
    jogMaxFeedSpin->setSuffix(" mm/min");
    jogMaxFeedSpin->setValue(m_jogMaxFeedMmMin);
    jogLayout->addRow("Maksymalny posuw JOG:", jogMaxFeedSpin);

    tabs->addTab(jogPage, "JOG" );

    auto *spindlePage = new QWidget(tabs ) ;
    auto *spindleLayout = new QFormLayout(spindlePage) ;

    auto *spindleMinSpin = new QSpinBox(spindlePage);
    spindleMinSpin->setRange(1, 100000);
    spindleMinSpin->setSuffix(" RPM");
    spindleMinSpin->setValue(m_spindleMinRpm);
     spindleLayout->addRow("Minimalne RPM:", spindleMinSpin);

    auto *spindleMaxSpin = new QSpinBox(spindlePage);
    spindleMaxSpin->setRange(1, 100000);
    spindleMaxSpin->setSuffix(" RPM");
    spindleMaxSpin->setValue(m_spindleMaxRpm);
    spindleLayout->addRow("Maksymalne RPM:", spindleMaxSpin);

    auto *spindleBaseSpin = new QSpinBox(spindlePage) ;
    spindleBaseSpin->setRange(1, 100000 );
    spindleBaseSpin->setSuffix(" RPM");
     spindleBaseSpin->setValue(m_baseSpindleRpm);
    spindleLayout->addRow("Bazowe RPM:", spindleBaseSpin);

    tabs->addTab(spindlePage, "Wrzeciono");

    auto *logPage = new QWidget(tabs);
    auto *logLayout = new QFormLayout(logPage);

    auto *logLinesSpin = new QSpinBox(logPage) ;
    logLinesSpin->setRange(0, 100000);
    logLinesSpin->setSpecialValueText("bez limitu");
    logLinesSpin->setValue(m_maxLogLines);
    logLayout->addRow("Limit linii logu:", logLinesSpin);

    tabs->addTab(logPage, "Log");

    mainLayout->addWidget(tabs);

     auto *buttons = new QDialogButtonBox (
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
        &dialog
        );
    mainLayout->addWidget(buttons);
 
    connect( buttons,  &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
     connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    const int previousBaudRate = m_transportBaudRate;

    m_transportBaudRate = baudRateSpin->value();
     m_statusPollIntervalMs = pollIntervalSpin->value();

    m_initialProgramChunkSize = initialChunkSpin->value();
    m_streamChunkSize = streamChunkSpin->value() ;
    m_streamRefillThreshold = refillThresholdSpin->value();
    m_programAddDelayMs = addDelaySpin->value();

    m_jogStepUm = jogStepCombo->currentData().toInt() ;
    m_jogMaxFeedMmMin = jogMaxFeedSpin->value();

    m_spindleMinRpm = spindleMinSpin->value();
     m_spindleMaxRpm = spindleMaxSpin->value() ;

    if (m_spindleMinRpm > m_spindleMaxRpm)  {
        const int oldMin = m_spindleMinRpm;
        m_spindleMinRpm = m_spindleMaxRpm;
        m_spindleMaxRpm = oldMin;
    }

    m_baseSpindleRpm = clampValue(
        spindleBaseSpin->value(),
        m_spindleMinRpm,
        m_spindleMaxRpm
        );

     m_maxLogLines = logLinesSpin->value();

    m_streamer->configure(32,
                          m_initialProgramChunkSize,
                          m_streamChunkSize,
                          m_streamRefillThreshold,
                          m_programAddDelayMs);
    updateStatusPollInterval();

    if (m_transport->isOpen() && previousBaudRate !=  m_transportBaudRate) {
        m_transport->setBaudRate( m_transportBaudRate) ; 
    }

    ui->labelSpindleRpmValue->setText(
        QString("%1% | %2 RPM")
            .arg(m_lastSpindleOverrideValue)
            .arg(calculateEffectiveSpindleRpm(m_lastSpindleOverrideValue))
        );

    updateJogUi();
     saveSettings( );

    appendLog("[APP] Zapisano ustawienia aplikacji");
}
