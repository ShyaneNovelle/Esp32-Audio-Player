# Changelog

All notable changes and milestones for the **ESP32 Audio Player** project are documented here.

## [1.0.0] - Laboratory Submission

### Added
- **Firmware Architecture:** Modular C++ classes (`AppButton`, `AppUi`, `AppAudio`, `AppNav`, `OledDisplay`, `PlayerLogic`) built on ESP-IDF and FreeRTOS.
- **Hardware Integration:**
  - 3x GPIO tactile push buttons with 10 ms polling, debouncing, and single/double-click detection.
  - 128 × 64 SSD1306 I²C OLED display driver with framebuffer.
  - DFPlayer Mini UART2 driver with 10-byte frame and checksum validation.
- **Storage:** Custom 1.9 MB flash partition for `info.json` and 32 × 32 monochrome track bitmaps (`0001.bin`–`0005.bin`).
- **Testing & Quality:** Hardware-independent `PlayerLogic` unit tests using Unity and static analysis configuration.
- **Documentation:** Complete `README.md` with architecture diagrams, wiring tables, task priorities, and pin configuration.

### Documentation & Tooling
- Added technology and course badges to `README.md`.
- Added `.editorconfig`, `CONTRIBUTING.md`, and `CHANGELOG.md`.
