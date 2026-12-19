<div align="center">

# ESP32 Audio Player

[![ESP-IDF](https://img.shields.io/badge/ESP--IDF-v5.x-blue?logo=espressif&logoColor=white)](https://docs.espressif.com/projects/esp-idf/)
[![C++](https://img.shields.io/badge/Language-C%2B%2B-00599C?logo=cplusplus&logoColor=white)](https://isocpp.org/)
[![FreeRTOS](https://img.shields.io/badge/RTOS-FreeRTOS-orange)](https://www.freertos.org/)
[![Platform](https://img.shields.io/badge/Hardware-ESP32--WROOM--32-red?logo=espressif&logoColor=white)](https://www.espressif.com/)
[![Course](https://img.shields.io/badge/Course-BCA152%20Microcontrollers-green)]()
[![PRs Welcome](https://img.shields.io/badge/PRs-welcome-brightgreen.svg)](https://github.com/ShyaneNovelle/Esp32_Audio_Player/pulls)

</div>


**Authors:**  
Shyane Novelle R. Canayan  
Miche Louie B. Acompañado  
Emmery Mendoza  

**Program:** BS Computer Applications — Mindanao State University – Iligan Institute of Technology (MSU-IIT)  
**Course:** BCA152 – Microcontrollers  
**Instructor:** Asst. Prof. Paul Rodolf P. Castor, M.Sc.

---

An offline MP3 music player built on the ESP32-WROOM-32. Songs are stored on a microSD card and decoded by a DFPlayer Mini module. A 128 × 64 OLED display shows the current track title and picture, and three push buttons control playback, navigation, volume, and mute. The firmware is written in C++ using ESP-IDF and FreeRTOS.

---

## Table of Contents

- [1. Project Overview](#1-project-overview)
- [2. Features](#2-features)
- [3. Learning Objectives](#3-learning-objectives)
- [4. System Architecture](#4-system-architecture)
- [5. FreeRTOS Architecture](#5-freertos-architecture)
- [6. Hardware](#6-hardware)
- [7. Pin Configuration](#7-pin-configuration)
- [8. Task Design](#8-task-design)
- [9. Priority Justification](#9-priority-justification)

## 1. Project Overview

This project is an offline MP3 music player. The ESP32 reads three push buttons, sends playback and volume commands to the DFPlayer Mini over UART, and shows the current track on the OLED display. The DFPlayer reads and decodes the MP3 files from the microSD card, so the ESP32 never handles audio samples.

The project is adapted from Chapter 5, "Project – Audio Player," of *Developing IoT Projects with ESP32, 2nd Edition* (Packt Publishing). The reference design uses an ESP32-S3-Box-Lite with an LCD, LVGL, and an audio codec, and it plays animal sounds. This version uses the laboratory kit listed in Section 6 and plays MP3 music, so the device operates as a music player.

## 2. Features

- **Playback:** Play and pause the selected track with a single click on the middle button.
- **Navigation:** Move to the previous or next track with the left and right buttons. The playlist wraps around at both ends.
- **Track display:** Each track shows its title and a 32 × 32 monochrome picture. Both update when the track changes.
- **Volume:** Raise or lower the volume in steps of 10 on a 0–100 scale.
- **Mute:** Mute and unmute with a single click on the middle button in volume mode.
- **Focus switching:** Double-click the middle button to switch between playlist and volume control. The focused control is drawn inverted.
- **Reply validation:** Every DFPlayer reply is checked for its start byte, end byte, and checksum. Corrupted frames are discarded.
- **Serial logging:** Every action is printed to the serial monitor, so the player can be debugged without the display.

### Button Control Mapping

| Button | Playlist mode (default) | Volume mode (after double-click) |
|---|---|---|
| Left | Previous track | Volume down by 10 |
| Middle, single click | Play or pause | Mute or unmute |
| Middle, double click | Switch to volume mode | Switch to playlist mode |
| Right | Next track | Volume up by 10 |

A single click takes effect about 350 ms after the press, because the firmware waits to rule out a double-click.

## 3. Learning Objectives
On completing this project, the student will be able to:

- Create and configure an ESP-IDF project with `idf.py`, including a custom flash partition table.
- Interface GPIO push buttons, an I²C OLED, and a UART-controlled MP3 module with an ESP32.
- Organize firmware into classes with separate responsibilities.
- Create FreeRTOS tasks with explicit priorities, and communicate between them using queues and a mutex.
- Design and implement a playback state machine.
- Separate hardware-independent decision logic from hardware drivers, and test that logic with Unity on a PC.
- Run static code analysis with cppcheck through PlatformIO.
- Use Git and GitHub for version control and project documentation.

## 4. System Architecture

### Component Responsibilities

| Class | File | Responsibility |
|---|---|---|
| `AppButton` | `main/AppButton.hpp` | Polls the three buttons every 10 ms, debounces them, detects single and double clicks, and posts events to a queue. |
| `AppUi` | `main/AppUi.hpp` | Owns the OLED and the focus state. Maps button and audio events to actions and redraws the screen. |
| `AppAudio` | `main/AppAudio.hpp` | Sends play, pause, resume, and volume commands to the DFPlayer. Validates replies and posts playback events. |
| `AppNav` | `main/AppNav.hpp` | Loads the playlist from `/spiffs/info.json` and moves the current index with wraparound. |
| `OledDisplay` | `main/OledDisplay.hpp` | SSD1306 I²C driver with a 1024-byte framebuffer. |
| `PlayerLogic` | `main/PlayerLogic.hpp` | Hardware-independent logic: volume steps, DFPlayer volume mapping, playlist wraparound, play-action selection, and track-number parsing. |

### Data Flow

![Data flow between tasks, queues, and hardware](docs/images/data-flow.png)

*Figure 1. Data flow between the application classes, FreeRTOS queues, and hardware.*

### Storage

- **Flash storage partition (1.9 MB):** `info.json` and the five picture files (`0001.bin` to `0005.bin`).
- **microSD card (FAT32):** The MP3 files, stored in a folder named `mp3`. The MP3 files are not included in this repository.

## 5. FreeRTOS Architecture

The firmware runs five FreeRTOS tasks. They communicate through two queues and one mutex. When a task has nothing to do, it waits in the Blocked state, so no task busy-waits.

- **Button queue** (10 entries of `eBtnEvent`): Written by `btn_poll` with a non-blocking send, and read by `btn_evt`.
- **Audio queue** (10 entries of `eAudioEvent`): Written by `AppAudio` when playback starts or stops, and read by `audio_evt`.
- **Mutex** (`m_lock` in `AppUi`): Taken by `btn_evt`, `audio_evt`, and `ui` before they read or change the playlist index, the focus state, the dirty flag, or the OLED framebuffer.
- **UART2 driver:** Installed at 9600 baud, 8N1, with a 256-byte receive buffer. The `dfp_rx` task reads it byte by byte with a 100 ms timeout.

## 6. Hardware

### Bill of Materials

| Component | Qty | Purpose |
|---|---|---|
| ESP32-WROOM-32 development board (4 MB flash) | 1 | Main controller |
| 0.96-inch I²C OLED, SSD1306, 128 × 64 | 1 | Track title, picture, and control display |
| Push buttons (tactile) | 3 | Playback, navigation, and volume control |
| DFPlayer Mini (MP3-TF-16P) | 1 | MP3 decoding from the microSD card |
| microSD card, FAT32 | 1 | Music storage |
| Small speaker, 8 Ω, 0.5 W | 1 | Audio output |
| Breadboard and jumper wires | — | Prototype wiring |

### Alternative Materials

The reference design in the book uses an ESP32-S3-Box-Lite. The laboratory kit uses the parts listed above instead. The table shows each reference part and its replacement.

| Reference (book) | This project | Effect on the design |
|---|---|---|
| ESP32-S3-Box-Lite with three physical buttons | ESP32-WROOM-32 with GPIO buttons | Buttons are read by polling GPIO, instead of through the board support package |
| 320 × 240 LCD with LVGL | 128 × 64 OLED with a custom SSD1306 driver | Text and bitmaps are drawn directly, instead of with LVGL widgets |
| Built-in codec and audio files in flash | DFPlayer Mini and microSD card | The DFPlayer decodes MP3 files; the ESP32 sends UART commands |
| Animal sounds and images | MP3 music and track pictures | The device is an MP3 player |

### Wiring and Power

- The OLED runs from the **3V3** pin. Never connect the OLED to 5 V.
- The DFPlayer runs from **VIN** (5 V).
- All GND pins share one ground rail.
- Connect the speaker to DFPlayer **SPK_1** and **SPK_2**. Polarity does not matter for this speaker.

## 7. Pin Configuration

The pin numbers below match the constants in the source code (`AppButton.hpp`, `AppAudio.hpp`, and `OledDisplay.hpp`).

| Signal | ESP32 pin | Connects to | Notes |
|---|---|---|---|
| OLED SDA | GPIO21 | OLED SDA | I²C data, internal pull-up enabled |
| OLED SCL | GPIO22 | OLED SCK (SCL) | I²C clock, 400 kHz |
| OLED VCC | 3V3 | OLED VCC | Never connect to 5 V |
| OLED GND | GND | OLED GND | Common ground |
| Left button | GPIO13 | Button leg A | Other leg to GND; active low with internal pull-up |
| Middle button | GPIO14 | Button leg A | Other leg to GND; active low with internal pull-up |
| Right button | GPIO27 | Button leg A | Other leg to GND; active low with internal pull-up |
| DFPlayer PX (RX) | GPIO16 (`TX_PIN`) | DFPlayer PX | ESP32 sends commands to the module. Optional 1 kΩ resistor in series |
| DFPlayer TX | GPIO17 (`RX_PIN`) | DFPlayer TX | The module sends replies to the ESP32 |
| DFPlayer VCC | VIN (5 V) | DFPlayer VCC | |
| DFPlayer GND | GND | DFPlayer GND | Common ground |
| Speaker | — | DFPlayer SPK_1 and SPK_2 | Red and black wires; polarity does not matter |

Some ESP32 boards print GPIO16 as RX2 and GPIO17 as TX2. Wire the module by GPIO number, as listed above.

Leave these DFPlayer pins unconnected: DAC_R, DAC_I, BUSY, USB+, USB−, ADKEY_1, ADKEY_2, IO_1, and IO_2.

## 8. Task Design

| Task | Created in | Priority | Stack (bytes) | Blocking behavior | Responsibility |
|---|---|---|---|---|---|
| `btn_poll` | `AppButton::init` | 4 | 3072 | `vTaskDelay`, 10 ms | Samples the buttons, debounces them, and detects double-clicks |
| `btn_evt` | `AppUi::start` | 3 | 4096 | Waits on the button queue | Handles button events and updates the UI state |
| `audio_evt` | `AppUi::start` | 3 | 3072 | Waits on the audio queue | Updates the Play/Pause label from playback events |
| `dfp_rx` | `AppAudio::init` | 2 | 3072 | UART read, 100 ms timeout | Reads DFPlayer replies and validates each 10-byte frame |
| `ui` | `AppUi::start` | 2 | 4096 | `vTaskDelay`, 30 ms | Redraws the OLED only when the state has changed |

## 9. Priority Justification

- **`btn_poll` (priority 4, highest):** A missed button press is visible to the user, so input sampling has the highest priority. The task sleeps for 10 ms between samples, so it uses little CPU and does not block the tasks below it.
- **`btn_evt` and `audio_evt` (priority 3):** These tasks respond to queued events and do short work, such as updating the state or sending one UART command. They run above the display and UART tasks, so user actions are handled before the next redraw.
- **`dfp_rx` and `ui` (priority 2):** `dfp_rx` waits on UART data with a timeout, and `ui` redraws only when the state has changed. A short delay in either task is not visible to the user.

**Design note:** The poll interval is 10 ms, not 5 ms. At the default 100 Hz FreeRTOS tick, `pdMS_TO_TICKS(5)` rounds down to 0 ticks, so the poll task never blocked. This starved the idle task, and the task watchdog reset the board during testing.

## 10. State Machine

### Playback State

![Playback state machine](docs/images/playback-state.png)

*Figure 2. Playback states (IDLE, PLAYING, and PAUSED), as defined by `logic::PlayState`.*

| Current state | Event | Action | Next state |
|---|---|---|---|
| IDLE | Middle click | Start the selected track | PLAYING |
| PLAYING | Middle click | Send the pause command | PAUSED |
| PAUSED | Middle click, same track | Send the resume command | PLAYING |
| PAUSED | Middle click, different track | Start the selected track from the beginning | PLAYING |
| PLAYING | DFPlayer reports the track finished (frame `0x3D`) | Set the state to IDLE and show Play | IDLE |

The left and right buttons change the track index but do not change the playback state.

### Focus State

![Focus state machine](docs/images/focus-state.png)

*Figure 3. Focus states (PLAYLIST and VOLUME), toggled by double-clicking the middle button.*

| Current focus | Event | Next focus |
|---|---|---|
| PLAYLIST (initial) | Double-click middle button | VOLUME |
| VOLUME | Double-click middle button | PLAYLIST |

The playback state and the focus state are independent. Changing focus does not stop playback.

## 11. Repository Structure

```text
Esp32_Audio_Player/
├── .gitignore                     Excludes build output and local files
├── CMakeLists.txt                 ESP-IDF project file
├── partitions.csv                 Flash layout: application 2 MB, storage 1.9 MB
├── sdkconfig.defaults             Project configuration
├── main/                          Firmware source
│   ├── CMakeLists.txt             Component build file
│   ├── audio_player.cpp           app_main and startup
│   ├── AppAudio.hpp               DFPlayer driver and playback control
│   ├── AppButton.hpp              Button polling, debounce, and double-click detection
│   ├── AppNav.hpp                 Playlist loaded from info.json
│   ├── AppUi.hpp                  Screen, focus, and event handling
│   ├── OledDisplay.hpp            SSD1306 driver
│   ├── PlayerLogic.hpp            Hardware-independent decision logic
│   ├── PlayerLogic.cpp            Translation unit used by static analysis
│   └── json.hpp                   nlohmann/json (third-party)
├── spiffs/                        Contents of the flash storage partition
│   ├── info.json                  Track titles, audio names, and picture names
│   └── 0001.bin to 0005.bin       32 × 32 monochrome pictures
├── tools/
│   └── make_bitmap.ps1            Converts a JPG to the 128-byte bitmap format
├── unit_tests/
│   ├── platformio.ini             PlatformIO settings for unit tests
│   └── test/
│       └── test_player_logic.cpp  Unit tests for PlayerLogic.hpp
└── docs/
    ├── images/                    Figures used in this README and the report
    ├── laboratory-report.md       Laboratory report
    ├── test_report.txt            Unit test output
    ├── check_report.txt           PlatformIO check output
    └── cppcheck_report.txt        cppcheck output for the application source
```

## 12. Getting Started

### Prerequisites

**Hardware:** The components listed in Section 6, a microSD card formatted as FAT32, and a USB data cable.

**Software:**
- ESP-IDF 5.5.x (tested with v5.5.6), used from the ESP-IDF PowerShell on Windows
- Git
- PlatformIO Core, for unit tests (https://platformio.org/install/cli)
- cppcheck 2.x, for static analysis (https://cppcheck.sourceforge.io/)

### Installation

1. Clone the repository:

```bash
git clone https://github.com/ShyaneNovelle/Esp32_Audio_Player.git
cd Esp32_Audio_Player
```

2. Wire the hardware as described in Section 7.

3. Prepare the microSD card:
   - Format the card as FAT32.
   - Create a folder named `mp3`.
   - Copy the music files into it, named `0001.mp3` to `0005.mp3`. The track number is read from the file name.
   - Insert the card into the DFPlayer **before** connecting USB.

### Building the Project

Open the **ESP-IDF PowerShell** in the project folder:

```powershell
cd C:\Users\USER\Documents\audio_player
idf.py set-target esp32
idf.py build
idf.py -p COM4 flash monitor
```

- Replace `COM4` with the port shown in Device Manager under **Ports (COM & LPT)**.
- `flash` writes the application and the `spiffs/` storage partition to the board.
- Press **EN** on the board to restart it. Exit the monitor with **Ctrl+]**.

Example startup output:

```text
I (572) audio_player: Animals loaded: 5
I (3082) OledDisplay: Device answered at 0x3C (attempt 1)
I (3122) OledDisplay: OLED initialized at 0x3C
I (3122) audio_player: Ready. Use the buttons to control playback.
```

If the OLED is not connected, the firmware logs a warning and continues to run without the display.

### Picture

![Hardware setup](docs/images/hardware-setup.jpg)

*Figure 4. Hardware setup: ESP32-WROOM-32, OLED display showing the track NIKI with the MUTE indicator, three push buttons, DFPlayer Mini with microSD card, and speaker.*

### Video

[Demonstration video] (https://youtu.be/3W8SO1fT_Y4)

## 13. Unit Testing

The unit tests cover the hardware-independent logic in `main/PlayerLogic.hpp`. They run on the PC and do not require the board.

```powershell
cd C:\Users\USER\Documents\audio_player\unit_tests
pio test -e native
```

| Group | Test | Verifies |
|---|---|---|
| Volume | `test_volume_up_adds_10` | 50 becomes 60 |
| Volume | `test_volume_up_stops_at_100` | Volume stays at 100 |
| Volume | `test_volume_down_subtracts_10` | 50 becomes 40 |
| Volume | `test_volume_down_stops_at_0` | Volume stays at 0 |
| Volume | `test_dfp_volume_50_maps_to_15` | The 0–100 scale maps to DFPlayer level 15 |
| Volume | `test_dfp_volume_100_maps_to_30` | 100 maps to DFPlayer level 30 |
| Navigation | `test_next_moves_forward` | Index 1 becomes 2 |
| Navigation | `test_next_wraps_to_first` | The last track wraps to the first |
| Navigation | `test_prev_moves_back` | Index 1 becomes 0 |
| Navigation | `test_prev_wraps_to_last` | The first track wraps to the last |
| Play button | `test_play_from_idle_starts_track` | Idle starts the selected track |
| Play button | `test_play_while_playing_pauses` | Playing pauses |
| Play button | `test_play_while_paused_same_file_resumes` | Paused resumes the same track |
| Play button | `test_play_while_paused_other_file_starts_new` | Paused starts a different track |
| Track number | `test_track_number_from_file_name` | `0003.mp3` gives track 3 |
| Track number | `test_track_number_rejects_non_track_name` | `dog.mp3` gives 0 and is rejected |

**Result:** 16 test cases, 16 succeeded, 0 failed. The full output is saved in `docs/test_report.txt`.

## 14. Static Code Analysis

### PlatformIO Check (cppcheck)

```powershell
cd C:\Users\USER\Documents\audio_player\unit_tests
pio check -e native
```

**Result:** No defects found in `PlayerLogic.hpp`, analyzed through `PlayerLogic.cpp`. Status: PASSED. The output is saved in `docs/check_report.txt`.

### cppcheck on the Application Source

```powershell
cd C:\Users\USER\Documents\audio_player
cppcheck --enable=warning,style,performance,portability --std=c++17 --suppress=missingIncludeSystem --suppress=*:*json.hpp main 2> docs\cppcheck_report.txt
```

**Result:** 2 findings in the application source, both style suggestions. Neither is a defect. The third-party `json.hpp` library is excluded from the analysis.

| Finding | File / Line | Cause | Resolution |
|---|---|---|---|
| Consider `std::any_of` instead of a raw loop (`useStlAlgorithm`) | `main/OledDisplay.hpp:60` | The init loop sends each command and stops at the first failed write. | Explained, not changed. The loop is correct and easy to read. |
| Consider `std::find_if` instead of a raw loop (`useStlAlgorithm`) | `main/AppUi.hpp:127` | `glyphFor()` searches the font table for a matching character. | Explained, not changed. The loop is short and returns the first match. |

The full report is saved in `docs/cppcheck_report.txt`.

## 15. Limitations

- **Maximum volume is 80.** The volume can be raised to 100, but above about 80 the sound distorts and the system becomes unstable. Keep the volume at 80 or lower. (80 corresponds to DFPlayer level 24.)
- **No automatic next track.** When a song finishes, the player stops and does not advance. Press the right button to select the next track, then the middle button to play it.
- **No saved state.** The volume and the last selected track are not stored. After a restart, the player starts at volume 50 and track 1.
- **Single-click delay.** A single click takes effect about 350 ms after the press, because the firmware waits to rule out a double-click.
- **Power sensitivity.** The DFPlayer and speaker draw current spikes during playback. If the board resets during playback, power the DFPlayer from a separate 5 V supply with its GND connected to the ESP32 GND.
- **Display.** The OLED is monochrome and 128 × 64, so pictures are limited to 32 × 32 black and white.
- **Output power.** The 0.5 W speaker limits the loudness.

## 16. Future Improvements

- Advance to the next track automatically when the DFPlayer reports that a track has finished.
- Limit the volume to 80 in the firmware, so the sound cannot distort.
- Save the volume and the last track to the NVS partition, and restore them at startup.
- Replace SPIFFS with LittleFS.
- Add a short beep when the volume changes.
- Wake the UI task with a task notification or an event group, instead of polling a dirty flag.
- Use `vTaskDelayUntil()` for the periodic button poll.
- Add a 1 kΩ series resistor on the DFPlayer RX line, and use a dedicated 5 V supply for the DFPlayer.

## 17. References and Acknowledgements

### References

1. Packt Publishing. *Developing IoT Projects with ESP32, 2nd Edition*, Chapter 5, "Project – Audio Player." https://github.com/PacktPublishing/Developing-IoT-Projects-with-ESP32-2nd-edition
2. Espressif Systems. *ESP-IDF Programming Guide*, v5.5. https://docs.espressif.com/projects/esp-idf/
3. FreeRTOS. *FreeRTOS Kernel Documentation*. https://www.freertos.org/
4. DFPlayer Mini (MP3-TF-16P). Manufacturer datasheet and serial command reference.
5. Niels Lohmann. *JSON for Modern C++* (nlohmann/json). https://github.com/nlohmann/json
6. ThrowTheSwitch. *Unity Test Framework*. https://github.com/ThrowTheSwitch/Unity
7. PlatformIO. *PlatformIO Core Documentation*. https://docs.platformio.org/
8. Daniel Marjamäki and the cppcheck contributors. *cppcheck: Static Analysis Tool for C/C++*. https://cppcheck.sourceforge.io/

### Acknowledgements

- Packt Publishing and the author of *Developing IoT Projects with ESP32, 2nd Edition*, whose project design this work adapts.
- The open-source communities behind ESP-IDF, FreeRTOS, nlohmann/json, Unity, PlatformIO, and cppcheck.
- Paul Rodolf P. Castor, for the laboratory guidance.

The MP3 files used for playback are not included in this repository.
