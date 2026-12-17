#include <QtTest/QtTest>

#include "uistate.h"

static UiStateInputs connectedIdle()
{
    UiStateInputs in;
    in.connected = true;
    in.programState = QStringLiteral("IDLE");
    return in;
}

class TestUiState : public QObject
{
    Q_OBJECT

private slots:
    void disconnectedDisablesControls();
    void idleWithoutProgram();
    void idleWithProgram();
    void idleWithRunningSpindle();
    void runningState();
    void pausedState();
    void errorStateAllowsStopRecovery();
    void jogModeDisablesProgramAndPortControls();
    void jogModeWithMotionActive();
    void jogSequenceActiveDisablesJogAndFeed();
};

void TestUiState::disconnectedDisablesControls()
{
    UiStateInputs in = connectedIdle();
    in.connected = false;
    in.programLoaded = true;

    const UiButtonState s = computeUiButtons(in);

    QVERIFY(!s.jogButton);
    QVERIFY(!s.feedOverrideSlider);
    QVERIFY(!s.loadFile);
    QVERIFY(!s.clearProgramText);
    QVERIFY(!s.sendProgram);
    QVERIFY(!s.run);
    QVERIFY(!s.pause);
    QVERIFY(!s.resume);
    QVERIFY(!s.stop);
    QVERIFY(!s.manualCommand);
    QVERIFY(s.portControls);
    QVERIFY(!s.jogGroups);
    QVERIFY(!s.spindleSlider);
    QVERIFY(!s.spindleStart);
    QVERIFY(!s.spindleStop);
}

void TestUiState::idleWithoutProgram()
{
    const UiButtonState s = computeUiButtons(connectedIdle());

    QVERIFY(s.jogButton);
    QVERIFY(s.feedOverrideSlider);
    QVERIFY(s.loadFile);
    QVERIFY(s.clearProgramText);
    QVERIFY(!s.sendProgram);
    QVERIFY(!s.run);
    QVERIFY(!s.pause);
    QVERIFY(!s.resume);
    QVERIFY(!s.stop);
    QVERIFY(s.manualCommand);
    QVERIFY(!s.portControls);
    QVERIFY(!s.jogGroups);
    QVERIFY(s.spindleSlider);
    QVERIFY(s.spindleStart);
    QVERIFY(!s.spindleStop);
}

void TestUiState::idleWithProgram()
{
    UiStateInputs in = connectedIdle();
    in.programLoaded = true;

    const UiButtonState s = computeUiButtons(in);

    QVERIFY(s.sendProgram);
    QVERIFY(s.run);
    QVERIFY(s.loadFile);
}

void TestUiState::idleWithRunningSpindle()
{
    UiStateInputs in = connectedIdle();
    in.programLoaded = true;
    in.spindleRunning = true;

    const UiButtonState s = computeUiButtons(in);

    QVERIFY(s.spindleSlider);
    QVERIFY(!s.spindleStart);
    QVERIFY(s.spindleStop);
    QVERIFY(!s.resume); /* resume requires PAUSED */
}

void TestUiState::runningState()
{
    UiStateInputs in = connectedIdle();
    in.programState = QStringLiteral("RUNNING");
    in.programLoaded = true;

    const UiButtonState s = computeUiButtons(in);

    QVERIFY(!s.jogButton);
    QVERIFY(s.feedOverrideSlider);
    QVERIFY(!s.loadFile);
    QVERIFY(!s.clearProgramText);
    QVERIFY(!s.sendProgram);
    QVERIFY(!s.run);
    QVERIFY(s.pause);
    QVERIFY(!s.resume);
    QVERIFY(s.stop);
    QVERIFY(s.manualCommand);
    QVERIFY(!s.spindleSlider);
    QVERIFY(!s.spindleStart);
    QVERIFY(!s.spindleStop);
}

void TestUiState::pausedState()
{
    UiStateInputs in = connectedIdle();
    in.programState = QStringLiteral("PAUSED");
    in.spindleRunning = true;

    UiButtonState s = computeUiButtons(in);

    QVERIFY(!s.pause);
    QVERIFY(s.resume);
    QVERIFY(s.stop);
    QVERIFY(!s.run);
    QVERIFY(s.spindleSlider);
    QVERIFY(!s.spindleStart);
    QVERIFY(s.spindleStop);
    QVERIFY(!s.jogButton);

    in.spindleRunning = false;
    s = computeUiButtons(in);
    QVERIFY(!s.resume);
    QVERIFY(s.spindleStart);
    QVERIFY(!s.spindleStop);
}

void TestUiState::errorStateAllowsStopRecovery()
{
    /* issue #3: ERROR must not lock the operator out - STOP resets the program */
    UiStateInputs in = connectedIdle();
    in.programState = QStringLiteral("ERROR");
    in.programLoaded = true;

    const UiButtonState s = computeUiButtons(in);

    QVERIFY(s.stop);
    QVERIFY(s.manualCommand);
    QVERIFY(s.feedOverrideSlider);
    QVERIFY(!s.run);
    QVERIFY(!s.pause);
    QVERIFY(!s.resume);
    QVERIFY(!s.jogButton);
    QVERIFY(!s.loadFile);
    QVERIFY(!s.clearProgramText);
    QVERIFY(!s.sendProgram);
    QVERIFY(!s.spindleSlider);
}

void TestUiState::jogModeDisablesProgramAndPortControls()
{
    UiStateInputs in = connectedIdle();
    in.programLoaded = true;
    in.jogModeEnabled = true;

    const UiButtonState s = computeUiButtons(in);

    QVERIFY(s.jogButton);
    QVERIFY(s.feedOverrideSlider);
    QVERIFY(s.jogGroups);
    QVERIFY(!s.loadFile);
    QVERIFY(!s.clearProgramText);
    QVERIFY(!s.sendProgram);
    QVERIFY(!s.run);
    QVERIFY(!s.pause);
    QVERIFY(!s.resume);
    QVERIFY(!s.stop);
    QVERIFY(!s.manualCommand);
    QVERIFY(!s.portControls);
    QVERIFY(!s.spindleSlider);
    QVERIFY(!s.spindleStart);
    QVERIFY(!s.spindleStop);
}

void TestUiState::jogModeWithMotionActive()
{
    UiStateInputs in = connectedIdle();
    in.jogModeEnabled = true;
    in.motionActive = true;

    UiButtonState s = computeUiButtons(in);
    QVERIFY(!s.jogButton);
    QVERIFY(!s.jogGroups);
    QVERIFY(s.feedOverrideSlider);

    s = computeUiButtons(in = connectedIdle());
    in.jogModeEnabled = true;
    in.programState = QStringLiteral("RUNNING");
    s = computeUiButtons(in);
    QVERIFY(!s.jogButton);
    QVERIFY(!s.jogGroups);
}

void TestUiState::jogSequenceActiveDisablesJogAndFeed()
{
    UiStateInputs in = connectedIdle();
    in.jogModeEnabled = true;
    in.jogSequenceActive = true;

    UiButtonState s = computeUiButtons(in);
    QVERIFY(!s.jogButton);
    QVERIFY(!s.jogGroups);
    QVERIFY(!s.feedOverrideSlider);

    in = connectedIdle();
    in.jogSequenceActive = true;
    s = computeUiButtons(in);
    QVERIFY(!s.feedOverrideSlider);
    QVERIFY(!s.jogButton);
}

QTEST_APPLESS_MAIN(TestUiState)
#include "test_uistate.moc"
