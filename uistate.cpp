#include "uistate.h"

UiButtonState computeUiButtons(const UiStateInputs &in)
{
    UiButtonState s;

    const bool connected = in.connected;
    const bool motionActive = in.motionActive;
    const bool logicalRunning = (in.programState == QLatin1String("RUNNING"));
    const bool logicalPaused = (in.programState == QLatin1String("PAUSED"));
    const bool logicalIdle = (in.programState == QLatin1String("IDLE"));
    const bool logicalError = (in.programState == QLatin1String("ERROR"));

    s.jogButton = connected && logicalIdle && !motionActive && !in.jogSequenceActive;
    s.feedOverrideSlider = connected && !in.jogSequenceActive;

    if (in.jogModeEnabled)
    {
        /* JOG mode locks out program, manual, port and spindle controls */
        s.jogGroups = connected && logicalIdle && !motionActive && !in.jogSequenceActive;
        return s;
    }

    s.loadFile = connected && logicalIdle && !motionActive;
    s.clearProgramText = s.loadFile;
    s.sendProgram = connected && logicalIdle && !motionActive && in.programLoaded;
    s.run = s.sendProgram;

    s.pause = connected && (logicalRunning || motionActive);
    s.stop = connected && (logicalRunning || logicalPaused || motionActive || logicalError);
    s.resume = connected && logicalPaused && in.spindleRunning;

    s.manualCommand = connected;
    s.portControls = !connected;

    const bool spindleManualAllowed = connected && (logicalIdle || logicalPaused);
    s.spindleSlider = spindleManualAllowed;
    s.spindleStart = spindleManualAllowed && !in.spindleRunning;
    s.spindleStop = spindleManualAllowed && in.spindleRunning;

    return s;
}
