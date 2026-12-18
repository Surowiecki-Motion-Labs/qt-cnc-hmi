# Changelog

All notable changes to the Qt HMI are documented in this file.
The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/)
and this project adheres to [Semantic Versioning](https://semver.org/).

## [1.4.0] - 2026-12-18

### Added
- Settings migration v1 -> v2 (`settingsmigration.h/.cpp`): legacy streaming defaults
  (`addDelay` 8 -> 2 ms, `chunk` 16 -> 32, `refill` 16 -> 1) are remapped once while
  custom values are preserved; migration state persisted under `app/settingsVersion`.
- Hardware status UI: `RTSTATUS` parser decodes `SPWM` (PWM duty), `SENA` (spindle relay)
  and `FLT` (fault source bitmask: E-stop, ALARM X/Y/Z, LIMIT X/Y/Z, HOMING);
  `formatSpindleHardware()` / `faultMaskToString()` helpers and new labels
  `labelSpindleHwValue` and `labelFaultValue` in the main window.
- Transport abstraction (`HmiTransport`): unified `readyRead`/`errorOccurred` interface
  over `QSerialPort` and `QTcpSocket` (`tcp://host:port`), so automatic reconnect works
  for both COM ports and the firmware simulator bridge. The port list includes
  `tcp://127.0.0.1:5555` (`cnc-sim --tcp 5555`); machine state persists across
  reconnects.
- Tests: `test_settingsmigration`, `test_hmitransport` (TCP roundtrip/error/reconnect),
  extended `test_cncprotocol`; optional real simulator bridge test `test_sim_bridge`
  when `CNC_SIM_EXE` is set; `ctest` now 11 suites.

### Changed
- `MainWindow` uses `HmiTransport` instead of `QSerialPort` directly; CMake requires
  Qt Network in addition to Widgets and SerialPort.
- README documents the TCP simulator bridge and hardware status fields.

## [1.3.0] - 2026-12-18

### Added
- Automatic serial reconnect (issue #6): pure `ConnectionMonitor` state machine
  (`Disconnected / Connected / Reconnecting`) with exponential backoff 500 ms -> 1 s -> 2 s
  -> 4 s -> 5 s (max 5 s), manual disconnect cancels retries, success resets backoff.
- `MainWindow` handles `QSerialPort::errorOccurred` (`ResourceError`, `DeviceNotFoundError`,
  `PermissionError`, `ReadError`, `WriteError`): stops polling, clears scheduler, aborts
  streaming, resets JOG, closes the port and disables frozen controls, then retries the
  same port automatically; after reconnect it resynchronises with `STATUS;` + `RTSTATUS;`
  and never auto-runs the program.
- Tests: `test_connectionmonitor` (9 cases); `ctest` now 8 suites.

## [1.2.0] - 2026-12-18

### Added
- `ProgramStreamer` (`programstreamer.h/.cpp`): pure streaming state machine for the
  32-line firmware program buffer — initial chunk up to 32 lines, refill on every `STATUS`
  using `FREE - pendingAdds` (stale snapshots cannot overfill), fill up to all free slots,
  automatic `RUN` resume after `ADD` lines when the firmware drains to IDLE, `OK:RUN`
  tracking (no premature completion on stale `IDLE`), ADD error handling and `abort()`.
- `cnc::nextStatusPollCommand()` (`cncprotocol`): STATUS poll priority over RTSTATUS while
  streaming still needs refill; alternating STATUS/RTSTATUS otherwise.
- Tests: `test_programstreamer` (9 cases), `test_streamthroughput` (deterministic virtual
  transport >=100 lines/s), `test_sim_streaming` (optional real `cnc-sim` measurement when
  `CNC_SIM_EXE` is set), poll-priority cases in `test_cncprotocol`.

### Changed
- Streaming defaults: initial chunk 32, refill chunk 32, refill threshold 1, ADD delay
  **2 ms** (was 8 ms), STATUS poll interval **25 ms** while streaming (was 100 ms alternating
  with RTSTATUS), refill no longer waits for `FREE >= 16` or 200 ms.
- MainWindow delegates program upload/streaming/completion to `ProgramStreamer`; settings
  dialog and `QSettings` defaults updated.
- Measured throughput: 187.5 lines/s with virtual transport; **141.5 lines/s** end-to-end
  with real `cnc-sim` (301 lines, 0.05 mm @ F600, including 500 ms cold start).

## [1.1.0] - 2026-12-17

### Added
- Pure protocol/formatting helpers (`cncprotocol.h/.cpp`): `STATUS` / `RTSTATUS` parsers
  (unknown fields such as `VER` are ignored), um -> mm formatting, effective spindle RPM
  and JOG feed calculations.
- Pure UI button-state helper (`uistate.h/.cpp`) mapping machine state to enabled controls.
- Qt Test suites (`tests/test_cncprotocol.cpp`, `tests/test_uistate.cpp`, `tests/test_version.cpp`)
  wired into CTest (`BUILD_TESTING`).
- GitHub Actions workflow `CI`: Qt 6 build + `ctest` on Ubuntu 24.04.
- Application version generated from CMake (`hmiversion.h`): shown in the window title,
  communication log and `QCoreApplication::applicationVersion()`.

### Changed
- Code cleanup: removed dead `sendSpindleRpm()` (unused; spindle RPM is set via the
  spindle start sequence), fixed member initialization order warning, enabled
  `-Wall -Wextra` for the HMI and test targets (clean build), added `.clang-format`
  for new/refactored code.
- Blocking `sleepMs()`/`processEvents()` sequences removed: program chunk upload, streaming
  refill, spindle start/stop sequences and single commands now use the non-blocking
  `CommandScheduler` (QTimer-based FIFO) so the UI is never re-entered while sending.
  Polling (`STATUS`/`RTSTATUS`) pauses automatically while scheduled commands are pending.

### Fixed
- ERROR state no longer locks the operator out: the STOP button is enabled in ERROR
  (STOP resets the failed program on the firmware side and returns the UI to IDLE).
- `STATUS` / `RTSTATUS` parsing moved out of the widget code and covered by tests.

## [1.0.0] - 2026-09-17

### Added
- Initial prototype baseline (engineering thesis): serial communication (Qt SerialPort),
  manual commands, G-code loading and buffered streaming (`ADD`/`RUN`, refill on `FREE`),
  `STATUS`/`RTSTATUS` polling, JOG mode (0.001-10 mm steps), feed/spindle override,
  logical spindle control, persistent `QSettings` and diagnostic log.

[1.4.0]: https://github.com/Surowiecki-Motion-Labs/qt-cnc-hmi/releases/tag/v1.4.0
[1.3.0]: https://github.com/Surowiecki-Motion-Labs/qt-cnc-hmi/releases/tag/v1.3.0
[1.2.0]: https://github.com/Surowiecki-Motion-Labs/qt-cnc-hmi/releases/tag/v1.2.0
[1.1.0]: https://github.com/Surowiecki-Motion-Labs/qt-cnc-hmi/releases/tag/v1.1.0
[1.0.0]: https://github.com/Surowiecki-Motion-Labs/qt-cnc-hmi/releases/tag/v1.0.0
