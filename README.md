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

`RTSTATUS` responses may carry extra fields (e.g. `VER=1.1.0` reported by firmware 1.1.0);
unknown keys are ignored by the HMI parser.

## Program Streaming

The STM32 firmware contains a limited program buffer.
The HMI sends an initial chunk of G-code lines and then periodically checks `STATUS`.
When the firmware reports enough free slots, the HMI sends the next chunk of lines.

This keeps the microcontroller memory usage small while still allowing long machining programs.

## Build

Requirements:

- Qt 6 with Widgets and SerialPort modules.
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

The version lives in `CMakeLists.txt` (`project(HMI VERSION 1.1.0 ...)`), is generated into
`hmiversion.h` and shown in the window title and communication log.
See [CHANGELOG.md](CHANGELOG.md); HMI 1.1.0 is meant to be used with firmware 1.1.0.

## Related Repository

This HMI is designed to work with the firmware repository:

[stm32h755-cnc-firmware](https://github.com/Surowiecki-Motion-Labs/stm32h755-cnc-firmware)

## Status

Prototype desktop HMI for a custom CNC controller.
The application is prepared for further development of visualization, diagnostics and machining workflow tools.
