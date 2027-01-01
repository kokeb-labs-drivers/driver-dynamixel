# Changelog

All notable changes to this repository are listed here. Versions follow [Semantic Versioning](https://semver.org/).
Entries under **Breaking** need source changes in code that used the affected API; any of them calls for a major
version bump (a minor bump before 1.0).

## [Unreleased]

### Breaking

- A `SetBaudRate()` or `Log()` hook with the wrong parameters is a compile error. It was taken for a missing hook
  and never called. A port with such a member under a hook's name must correct its signature or rename it.

### Added

- Tests of the register and table values, limits and edges. Mutation testing is now a check of the CI gate at
  the standard level (80 % kill rate); mutants that cannot change behaviour are listed with their reason in
  `_config/mutation-equivalents.yml`.
- DYNAMIXEL bus-master driver: protocol 1.0 and 2.0 over a half-duplex UART, through a UART port you write.
- Ping, Read, Write, Reg Write, Action, Factory Reset, Reboot, Clear, Control Table Backup, Sync Read, Sync Write,
  Fast Sync Read, Bulk Read, Bulk Write and Fast Bulk Read, with one `DeviceReply` per servo.
- Control tables for 47 model numbers in 9 families, typed register access, `ReadFeedback()`, indirect addresses
  and baud schemes.
- Reply search that skips noise, echo and late packets; `LineFault` and `EchoMismatch` for wiring faults.
- A torque-off stop that is never refused, even when the input flush fails, and is sent three times when no answer can
  confirm it; `Reboot()` is sent the same way; destructive instructions behind `Config::allow_destructive`.
- `DisableTorqueAt()`: the same stop for a servo whose family is not in the catalogue.
- Typed calls and the stop refuse a family that does not speak the bus protocol, sending nothing.
- Host example, ESP32 example (UART in RS-485 half-duplex mode, not verified on hardware), two fuzz targets with
  corpora.
- Declares its hardware level in `driver.yml` (`hardware.level: H0`, host model only) and in the README badge; nothing
  in this driver is verified on a chip.

### Changed

- The ESP32 examples build with espidf-tools v1.1.0, which takes ESP-IDF v5.5.7 (Mbed TLS 3.6.8 security fixes) instead
  of the moving `release/v5.5`; the CI container has the same commit.
- **plan-driver skill: the driver stands on its own.** The plan no longer surveys kb-core or proposes
  concepts to it; section 5 lists what the driver asks of its own port and board instead.
- Takes driver-template #45: `tools/preflight.sh --container` also runs the ESP32 example builds and the MISRA scan, and
  the host tests accept the GCC 10 floor.
- Builds and passes its tests with the declared compiler floor, GCC 10 and Clang 13 (`language.compilers`), as the
  weekly floor job checks.
- The `_u8`, `_u16` and `_u32` literal operators are `constexpr` instead of `consteval` on Clang 13 (Clang 13 leaves a
  consteval call in a template member unevaluated and then fails to link); a literal that does not fit is still a
  compile error where it is a constant expression, and traps where it is not. Other compilers are unchanged.
