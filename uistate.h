#ifndef UISTATE_H
#define UISTATE_H

#include <QString>

/*
 * Pure mapping from application state to enabled/disabled UI controls.
 * Extracted from MainWindow so button behaviour for every machine state
 * (including ERROR recovery) can be unit tested.
 */
struct UiStateInputs
{
    bool connected = false;
    QString programState = QStringLiteral("IDLE");
    bool motionActive = false;
    bool jogModeEnabled = false;
    bool jogSequenceActive = false;
    bool spindleRunning = false;
    bool programLoaded = false;
};

struct UiButtonState
{
    bool jogButton = false;
    bool feedOverrideSlider = false;

    bool loadFile = false;
    bool clearProgramText = false;
    bool sendProgram = false;
    bool run = false;
    bool pause = false;
    bool resume = false;
    bool stop = false;

    bool manualCommand = false;
    bool portControls = false;

    bool jogGroups = false;

    bool spindleSlider = false;
    bool spindleStart = false;
    bool spindleStop = false;
};

UiButtonState computeUiButtons(const UiStateInputs &in);

#endif // UISTATE_H
