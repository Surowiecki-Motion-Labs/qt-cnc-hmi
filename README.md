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
mainwindow_status.cpp       STATUS/RTSTATUS parsing and UI updates
mainwindow_jog.cpp          Jog mode logic
mainwindow_feed.cpp         feed override handling
mainwindow_spindle.cpp      spindle control
mainwindow_settings.cpp     settings dialog and persistent configuration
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
```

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

## Related Repository

This HMI is designed to work with the firmware repository:

[stm32h755-cnc-firmware](https://github.com/Surowiecki-Motion-Labs/stm32h755-cnc-firmware)

## Status

Prototype desktop HMI for a custom CNC controller.
The application is prepared for further development of visualization, diagnostics and machining workflow tools.
