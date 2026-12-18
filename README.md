# SMS CNC Control System - Qt HMI

Desktop operator panel for **SMS CNC Control System**, developed under **Surowiecki Motion Labs**.
The application is written in C++ with Qt Widgets and communicates with the firmware through USB CDC exposed as a virtual COM port.

## Main Features

- Serial communication using Qt SerialPort.
- Manual command sending.
- G-code file loading.
- Buffered program transfer using `ADD` and `RUN`.
- Streaming refill based on `STATUS` and free buffer slots.
- Real-time status polling using `STATUS` and `RTSTATUS`.
- Jog mode implemented as short generated G-code programs.
- Feed override and spindle override controls.
- Logical spindle control.
- Persistent application settings using `QSettings`.
- Communication log for diagnostics.

## Project Structure

```text
main.cpp                    application entry point
mainwindow.ui               Qt Widgets user interface
mainwindow.h                MainWindow declaration and application state
mainwindow.cpp              construction, initialization and signal wiring
mainwindow_serial.cpp       COM port handling and text command transport
mainwindow_program.cpp      G-code file loading and program control
mainwindow_status.cpp       STATUS/RTSTATUS response handling and UI updates
mainwindow_jog.cpp          Jog mode logic
mainwindow_feed.cpp         feed override handling
mainwindow_spindle.cpp      spindle control
mainwindow_settings.cpp     settings dialog and persistent configuration
cncprotocol.h/.cpp          pure STATUS/RTSTATUS parsing and calculations (unit tested)
uistate.h/.cpp              pure button-state logic per machine state (unit tested)
cmdscheduler.h/.cpp         non-blocking FIFO command scheduler with per-command delay (unit tested)
programstreamer.h/.cpp     pure program streaming state machine: initial chunk, refill, RUN resume, completion (unit tested)
connectionmonitor.h/.cpp   pure serial reconnect policy: states, exponential backoff, manual cancel (unit tested)
settingsmigration.h/.cpp   legacy QSettings streaming defaults migration (unit tested)
hmitransport.h/.cpp        unified COM / TCP simulator bridge transport (unit tested)
hmiversion.h.in             version header template generated from CMake
tests/                      Qt Test suites (CTest)
```

## Communication Model

The HMI does not generate real-time step pulses.
It sends high-level text commands to the STM32 controller and displays responses.
Motion timing, STEP/DIR generation and axis state updates are handled by the firmware.

Example commands:

```text
ADD:G91;
ADD:G1 X1000 F100;
ADD:G90;
RUN;
STATUS;
RTSTATUS;
VER;
```

`RTSTATUS` responses may carry extra fields (e.g. `VER=1.6.0` reported by firmware 1.6.0,
`SPWM`/`SENA` spindle outputs); unknown keys are ignored by the HMI parser.

## Connection Recovery

When the serial port disappears (`QSerialPort::errorOccurred`), the HMI stops polling,
clears the command scheduler, aborts streaming, resets JOG, closes the port and disables
the controls instead of freezing. `ConnectionMonitor` automatically retries the same port
with exponential backoff (500 ms up to 5 s). After reconnect the HMI requests fresh
`STATUS;` + `RTSTATUS;` snapshots and never restarts the program automatically.
A manual disconnect cancels pending reconnect attempts.

The port list contains a **`tcp://127.0.0.1:5555`** bridge entry. Start the firmware
simulator with `cnc-sim --tcp 5555`, select this entry in the HMI and connect: the same
protocol runs over TCP, state persists across disconnects, and HMI reconnect can be tested
without hardware. The simulator bridge uses the same reconnect state machine as a COM port.

## Hardware status in the UI

`RTSTATUS` fields `SPWM`/`SENA` are shown under the spindle controls as PWM duty and relay
state; `FLT` is decoded into human-readable fault sources (`ESTOP`, `ALARM_X/Y/Z`,
`LIMIT_X/Y/Z`, `HOMING`) in the machine status panel. Legacy QSettings values from HMI
<= 1.2 (8 ms ADD delay, chunk/refill 16) are migrated once to the new streaming defaults.

## Program Streaming

The STM32 firmware contains a limited 32-line program buffer.
The HMI sends an initial chunk of up to 32 lines, then refills on every `STATUS` report
as soon as slots are free (`FREE minus pending ADD commands`). While streaming needs
refilling, `STATUS` is polled every 25 ms with priority over `RTSTATUS`.
`ADD` commands are paced at 2 ms by `CommandScheduler`; if the firmware buffer drains to
`IDLE` while lines remain, the HMI queues the next `ADD` batch followed by `RUN`.
Measured end-to-end throughput with the firmware simulator: **141.5 lines/s** (virtual
transport test: 187.5 lines/s).

## Build

Requirements:

- Qt 6 with Widgets, SerialPort and Network modules.
- CMake.
- C++17 compiler.

Example build:

```powershell
cmake -S . -B build
cmake --build build
```

### Tests

Tests are built by default (`BUILD_TESTING=ON`) and use Qt Test + CTest:

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

GitHub Actions (`.github/workflows/ci.yml`) builds the HMI and runs `ctest` on Ubuntu 24.04
with Qt 6 (`qt6-base-dev`, `qt6-serialport-dev`).

### Code style

New and refactored code follows `.clang-format` in the repository root
(`clang-format -i <files>`). The HMI and test targets are built with `-Wall -Wextra`
and must stay warning-free.

### Versioning

The version lives in `CMakeLists.txt` (`project(HMI VERSION 1.4.0 ...)`), is generated into
`hmiversion.h` and shown in the window title and communication log.
See [CHANGELOG.md](CHANGELOG.md); HMI 1.4.0 is meant to be used with firmware 1.6.0
(and remains compatible with 1.1.x protocol).

## Related Repository

This HMI is designed to work with the firmware repository:

[stm32h755-cnc-firmware](https://github.com/Surowiecki-Motion-Labs/stm32h755-cnc-firmware)

## Status

Prototype desktop HMI for a custom CNC controller.
The application is prepared for further development of visualization, diagnostics and machining workflow tools.
