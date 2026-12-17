# Changelog

All notable changes to the Qt HMI are documented in this file.
The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/)
and this project adheres to [Semantic Versioning](https://semver.org/).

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

[1.1.0]: https://github.com/Surowiecki-Motion-Labs/qt-cnc-hmi/releases/tag/v1.1.0
[1.0.0]: https://github.com/Surowiecki-Motion-Labs/qt-cnc-hmi/releases/tag/v1.0.0
