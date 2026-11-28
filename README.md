# ESP32 Audio Player

An offline MP3 player for the ESP32-WROOM-32. Songs are stored on a microSD card and decoded by a DFPlayer Mini. A 128×64 OLED shows the current track, and three push buttons control playback, navigation, volume, and mute. The firmware is written in C++ with ESP-IDF and FreeRTOS.

**Author:** Shyane Novelle Canayan
**Course:** BCA152 – Microcontrollers
**Repository:** https://github.com/ShyaneNovelle/Esp32_Audio_Player

---

## 1. Project Overview

This project is an offline MP3 music player. The ESP32 reads three push buttons, sends playback and volume commands to the DFPlayer over UART, and shows the track title and picture on an OLED display. The DFPlayer reads the MP3 files from a microSD card and decodes them, so the ESP32 does not need to handle audio data.

The project is adapted from Chapter 5, "Project – Audio Player," of *Developing IoT Projects with ESP32, 2nd Edition* (Packt Publishing). The reference design uses an ESP32-S3-Box-Lite with an LCD and LVGL, and it plays animal sounds. This version uses the laboratory kit hardware and plays MP3 music, so it functions as a music player.

## 2. Features

- Play and pause the selected track with a single click on the middle button (playlist mode).
- Previous and next track with the left and right buttons (playlist mode). Navigation wraps around the playlist.
- Each track shows its title and a 32×32 monochrome picture, which updates when the track changes.
- Volume up and down in steps of 10 on a 0–100 scale, using the left and right buttons (volume mode).
- Mute and unmute with a single click on the middle button (volume mode).
- Double-click the middle button to switch focus between the playlist and the volume control. The focused control is drawn inverted.
- DFPlayer replies are checked with a checksum, so corrupted serial data is discarded.
- Every action is printed to the serial monitor, so the player can be debugged without a screen.

## 3. Learning Objectives

After completing this project, the student is able to:

- Create and configure an ESP-IDF project with `idf.py`, including a custom partition table.
- Interface GPIO push buttons, an I²C OLED, and a UART-controlled MP3 module with an ESP32.
- Organize firmware into classes with clearly separated responsibilities.
- Create FreeRTOS tasks with explicit priorities, and communicate between them using queues and a mutex.
- Implement a playback state machine.
- Separate hardware-independent decision logic from hardware drivers, and test that logic with Unity on a PC.
- Run static code analysis with cppcheck through PlatformIO.
- Use Git for version control.

## 4. System Architecture

### 4.1 Component Responsibilities

| Class | File | Responsibility |
|---|---|---|
| `AppButton` | `main/AppButton.hpp` | Polls the three buttons every 10 ms, debounces them, detects single and double clicks, and posts events to a queue. |
| `AppUi` | `main/AppUi.hpp` | Owns the OLED and the focus state. Maps button and audio events to actions and redraws the screen. |
| `AppAudio` | `main/AppAudio.hpp` | Sends play, pause, resume, and volume commands to the DFPlayer. Validates replies and posts playback events. |
| `AppNav` | `main/AppNav.hpp` | Loads the playlist from `/spiffs/info.json` and moves the current index with wraparound. |
| `OledDisplay` | `main/OledDisplay.hpp` | SSD1306 I²C driver with a 1024-byte framebuffer. |
| `PlayerLogic` | `main/PlayerLogic.hpp` | Hardware-independent logic: volume steps, DFPlayer volume mapping, playlist wraparound, play-action selection, and track-number parsing. |

### 4.2 Data Flow

```mermaid
flowchart LR
    BTN["Push buttons<br/>GPIO13 / GPIO14 / GPIO27"] --> APPBTN["AppButton<br/>btn_poll task"]
    APPBTN -- "button queue" --> APPUI["AppUi<br/>btn_evt, audio_evt, ui tasks"]
    APPUI --> APPNAV["AppNav<br/>playlist from info.json"]
    APPUI --> APPAUDIO["AppAudio<br/>dfp_rx task"]
    APPAUDIO -- "UART2 commands" --> DFP["DFPlayer Mini"]
    DFP -- "UART2 replies" --> APPAUDIO
    APPAUDIO -- "audio queue" --> APPUI
    APPUI --> OLED["OLED SSD1306<br/>GPIO21 / GPIO22"]
    SD["microSD card<br/>mp3 folder"] --> DFP
    DFP --> SPK["Speaker"]
```

### 4.3 Storage

- **Flash (storage partition, 1.9 MB):** `info.json` and the five picture files (`0001.bin` to `0005.bin`).
- **microSD card (FAT32):** the MP3 files, in a folder named `mp3`. The MP3 files are not included in this repository.

## 5. FreeRTOS Architecture

The firmware runs five FreeRTOS tasks. They communicate through two queues and one mutex, and each task blocks while it waits, so no task busy-waits.

- **Button queue** (10 entries of `eBtnEvent`): written by `btn_poll` with a non-blocking send, and read by `btn_evt`.
- **Audio queue** (10 entries of `eAudioEvent`): written by the DFPlayer receive path and by playback commands, and read by `audio_evt`.
- **Mutex** (`m_lock` in `AppUi`): taken by `btn_evt`, `audio_evt`, and `ui` before they read or change the playlist index, the focus state, the dirty flag, or the OLED framebuffer.
- **UART driver:** installed with a 256-byte receive buffer. `dfp_rx` reads it byte by byte with a 100 ms timeout.

The sections below describe the tasks, their priorities, and the playback state machine.

## 6. Hardware

### 6.1 Bill of Materials

| Component | Qty | Used in this project | Reference design (Packt, Chapter 5) |
|---|---|---|---|
| ESP32-WROOM-32 DevKit | 1 | Main controller, 4 MB flash | ESP32-S3-Box-Lite |
| 0.96" I²C OLED, SSD1306 | 1 | 128×64 monochrome display | 320×240 LCD with LVGL |
| Push buttons | 3 | Playback, navigation, and volume control | Buttons on the Box-Lite, through the BSP |
| DFPlayer Mini (MP3-TF-16P) | 1 | MP3 decoding from the SD card | Audio codec through the BSP |
| microSD card (FAT32) | 1 | Music storage | Flash storage partition |
| Small speaker, 8 Ω, 0.5 W | 1 | Audio output | Built-in speaker |
| Breadboard and jumper wires | — | Prototype wiring | — |

**Power:** The OLED runs from the 3V3 pin. The DFPlayer runs from VIN (5 V). Connect all GND pins to a common ground rail.

## 7. Pin Configuration

The pin numbers below match the constants in the source code (`AppButton.hpp`, `AppAudio.hpp`, and `OledDisplay.hpp`).

| Signal | ESP32 pin | Connects to | Notes |
|---|---|---|---|
| OLED SDA | GPIO21 | OLED SDA | I²C data, internal pull-up enabled |
| OLED SCL | GPIO22 | OLED SCK (SCL) | I²C clock, 400 kHz |
| OLED VCC | 3V3 | OLED VCC | Never connect to 5 V |
| OLED GND | GND | OLED GND | Common ground |
| Left button | GPIO13 | Button leg A | Other leg to GND, active low |
| Middle button | GPIO14 | Button leg A | Other leg to GND, active low |
| Right button | GPIO27 | Button leg A | Other leg to GND, active low |
| DFPlayer PX (RX) | GPIO16 (`TX_PIN`) | DFPlayer PX | ESP32 sends commands to the module. Optional 1 kΩ resistor in series. |
| DFPlayer TX | GPIO17 (`RX_PIN`) | DFPlayer TX | The module sends replies to the ESP32 |
| DFPlayer VCC | VIN (5 V) | DFPlayer VCC | |
| DFPlayer GND | GND | DFPlayer GND | Common ground |
| Speaker (red) | — | DFPlayer SPK_1 | Polarity does not matter for this speaker |
| Speaker (black) | — | DFPlayer SPK_2 | |

Some ESP32 boards print GPIO16 as RX2 and GPIO17 as TX2. Wire the module by GPIO number, as listed above.

Leave these DFPlayer pins unconnected: DAC_R, DAC_I, BUSY, USB+, USB−, ADKEY_1, ADKEY_2, IO_1, and IO_2.

**SD card:** Format as FAT32. Create a folder named `mp3` containing `0001.mp3` to `0005.mp3`. The track number is read from the file name, and a name without a number is rejected.

## 8. Task Design

| Task | Created in | Priority | Stack (bytes) | Blocking behavior | Responsibility |
|---|---|---|---|---|---|
| `btn_poll` | `AppButton::init` | 4 | 3072 | `vTaskDelay` 10 ms | Samples the buttons, debounces them, and detects double-clicks |
| `btn_evt` | `AppUi::start` | 3 | 4096 | Waits on the button queue | Handles button events and changes the UI state |
| `audio_evt` | `AppUi::start` | 3 | 3072 | Waits on the audio queue | Updates the Play/Pause label and state |
| `dfp_rx` | `AppAudio::init` | 2 | 3072 | UART read, 100 ms timeout | Reads DFPlayer replies and validates each 10-byte frame |
| `ui` | `AppUi::start` | 2 | 4096 | `vTaskDelay` 30 ms | Redraws the OLED only when the state has changed |

### Button Control Mapping

| Button | Playlist mode (default) | Volume mode (after double-click) |
|---|---|---|
| Left (GPIO13) | Previous track | Volume down by 10 |
| Middle (GPIO14), single click | Play or pause | Mute or unmute |
| Middle (GPIO14), double click | Switch to volume mode | Switch to playlist mode |
| Right (GPIO27) | Next track | Volume up by 10 |

A single click takes effect about 350 ms after the press, because the firmware waits to rule out a double-click.

## 9. Priority Justification

- **`btn_poll` (4):** Highest priority, because a missed button press is visible to the user. The task sleeps for 10 ms between samples, so it uses little CPU and never blocks the tasks below it.
- **`btn_evt` and `audio_evt` (3):** These tasks respond to queued events and do short work, such as a state update or one UART command. They run above the display and UART parser so that user actions are processed before the next redraw.
- **`dfp_rx` and `ui` (2):** `dfp_rx` waits on UART data with a timeout, and `ui` redraws only when the state changes. A short delay in either one is not visible to the user.

**Design note:** The poll interval is 10 ms, not 5 ms. At the default 100 Hz FreeRTOS tick, `pdMS_TO_TICKS(5)` rounds down to 0 ticks. The poll task then never blocked, and the task watchdog reset the board during testing.

## 10. State Machine

### 10.1 Playback State

The playback state is `IDLE`, `PLAYING`, or `PAUSED`, as defined by `logic::PlayState`.

```mermaid
stateDiagram-v2
    [*] --> IDLE
    IDLE --> PLAYING : Middle click (start selected track)
    PLAYING --> PAUSED : Middle click (pause)
    PAUSED --> PLAYING : Middle click (resume same track)
    PAUSED --> PLAYING : Middle click (start different track)
    PLAYING --> IDLE : Track finished (DFPlayer frame 0x3D)
```

| Current state | Event | Action | Next state |
|---|---|---|---|
| IDLE | Middle click | Start the selected track | PLAYING |
| PLAYING | Middle click | Send pause command | PAUSED |
| PLAYING | Left or right button | Change track index; playback continues | PLAYING |
| PAUSED | Middle click, same track | Send resume command | PLAYING |
| PAUSED | Middle click, different track | Start the selected track from the beginning | PLAYING |
| PLAYING | DFPlayer reports the track finished | Set state to IDLE and update the label to Play | IDLE |

### 10.2 Focus State

```mermaid
stateDiagram-v2
    [*] --> PLAYLIST
    PLAYLIST --> VOLUME : Double-click middle button
    VOLUME --> PLAYLIST : Double-click middle button
```

## 11. Repository Structure

```
Esp32_Audio_Player/
├── .gitignore
├── CMakeLists.txt               ESP-IDF project file
├── partitions.csv               Flash layout: app 2 MB, storage 1.9 MB
├── sdkconfig.defaults           Project configuration
├── main/
│   ├── CMakeLists.txt           Component build file
│   ├── audio_player.cpp         app_main and startup
│   ├── AppAudio.hpp             DFPlayer driver and playback
│   ├── AppButton.hpp            Button polling, debounce, double-click
│   ├── AppNav.hpp               Playlist loaded from info.json
│   ├── AppUi.hpp                Screen, focus, and event handling
│   ├── OledDisplay.hpp          SSD1306 driver
│   ├── PlayerLogic.hpp          Decision logic with no hardware code
│   ├── PlayerLogic.cpp          Translation unit for static analysis
│   └── json.hpp                 nlohmann/json (third-party)
├── spiffs/
│   ├── info.json                Track titles, audio names, image names
│   └── 0001.bin – 0005.bin      32×32 monochrome pictures
├── tools/
│   └── make_bitmap.ps1          Converts a JPG to the 128-byte bitmap format
├── unit_tests/
│   ├── platformio.ini           PlatformIO settings for unit tests
│   └── test/
│       └── test_player_logic.cpp
└── docs/
    ├── laboratory-report.md
    ├── test_report.txt
    ├── check_report.txt
    └── cppcheck_report.txt
```

## 12. Getting Started

### 12.1 Prerequisites

**Hardware:** the components listed in Section 6, a microSD card formatted as FAT32, and a USB data cable.

**Software:**

- ESP-IDF 5.5.x (tested with v5.5.6), on Windows with the ESP-IDF PowerShell
- Git
- PlatformIO Core, for unit tests only (https://platformio.org/install/cli)
- cppcheck 2.x, for static analysis (https://cppcheck.sourceforge.io/)

### 12.2 Installation

Clone the repository:

```bash
git clone https://github.com/ShyaneNovelle/Esp32_Audio_Player.git
cd Esp32_Audio_Player
```

Wire the hardware as described in Section 7, then prepare the SD card:

1. Format the card as FAT32.
2. Create a folder named `mp3`.
3. Copy five MP3 files into it, named `0001.mp3` to `0005.mp3`.
4. Insert the card into the DFPlayer before you connect USB.

### 12.3 Building the Project

Open the **ESP-IDF PowerShell** in the project folder:

```
cd C:\Users\USER\Documents\audio_player
idf.py set-target esp32
idf.py build
idf.py -p COM4 flash monitor
```

- Replace `COM4` with the port shown in Device Manager under **Ports (COM & LPT)**.
- `flash` writes the application and the `spiffs/` storage partition to the board.
- Press **EN** on the board to restart it, and exit the monitor with **Ctrl+]**.

Expected startup output:

```
I (572) audio_player: Animals loaded: 5
I (3082) OledDisplay: Device answered at 0x3C (attempt 1)
I (3122) OledDisplay: OLED initialized at 0x3C
I (3122) audio_player: Ready. Use the buttons to control playback.
```

If the OLED is not connected, the firmware logs `OLED not found: running without the screen` and continues to run.

### 12.4 Picture

![Hardware setup](docs/images/hardware-setup.jpg)
*Figure 1. Hardware setup: ESP32-WROOM-32, OLED, three push buttons, DFPlayer Mini, and speaker.*

![OLED display](docs/images/oled-display.jpg)
*Figure 2. OLED showing the track title, picture, and playback controls.*

### 12.5 Video

[Demonstration video](https://[insert-video-link])

## 13. Unit Testing

Unit tests cover the hardware-independent logic in `main/PlayerLogic.hpp`. They run on the PC and do not require the board.

```
cd C:\Users\USER\Documents\audio_player\unit_tests
pio test -e native
```

| Group | Test | Verifies |
|---|---|---|
| Volume | `test_volume_up_adds_10` | 50 becomes 60 |
| Volume | `test_volume_up_stops_at_100` | Volume stays at 100 |
| Volume | `test_volume_down_subtracts_10` | 50 becomes 40 |
| Volume | `test_volume_down_stops_at_0` | Volume stays at 0 |
| Volume | `test_dfp_volume_50_maps_to_15` | 0–100 scale maps to DFPlayer level 15 |
| Volume | `test_dfp_volume_100_maps_to_30` | 100 maps to DFPlayer level 30 |
| Navigation | `test_next_moves_forward` | Index 1 becomes 2 |
| Navigation | `test_next_wraps_to_first` | Last track wraps to the first |
| Navigation | `test_prev_moves_back` | Index 1 becomes 0 |
| Navigation | `test_prev_wraps_to_last` | First track wraps to the last |
| Play button | `test_play_from_idle_starts_track` | Idle starts the selected track |
| Play button | `test_play_while_playing_pauses` | Playing pauses |
| Play button | `test_play_while_paused_same_file_resumes` | Paused resumes the same track |
| Play button | `test_play_while_paused_other_file_starts_new` | Paused starts a different track |
| Track number | `test_track_number_from_file_name` | `0003.mp3` gives track 3 |
| Track number | `test_track_number_rejects_non_track_name` | `dog.mp3` gives 0 (rejected) |

**Result:** `16 test cases: 16 succeeded`. The full output is saved in `docs/test_report.txt`.

## 14. Static Code Analysis

### 14.1 PlatformIO Check (cppcheck)

```
cd C:\Users\USER\Documents\audio_player\unit_tests
pio check -e native
```

**Result:** `No defects found` for `PlayerLogic.cpp`, which includes `PlayerLogic.hpp`. Status: PASSED. The output is saved in `docs/check_report.txt`.

### 14.2 cppcheck on the Application Source

```
cd C:\Users\USER\Documents\audio_player
cppcheck --enable=warning,style,performance,portability --std=c++17 --suppress=missingIncludeSystem --suppress=*:*json.hpp main 2> docs\cppcheck_report.txt
```

**Result:** [N] findings in the application files. Each finding was reviewed, and the findings table below records the resolution. The third-party `json.hpp` library is excluded from the analysis.

| Finding | File / Line | Cause | Resolution |
|---|---|---|---|
| [Warning ID and message] | [file:line] | [Why the tool flagged it] | [How it was fixed, or why it is safe] |

The full report is saved in `docs/cppcheck_report.txt`.

## 15. Limitations

- **Maximum volume:** The volume can be raised to 100, but at that level the sound distorts and the system becomes unstable. The recommended maximum is **80** (DFPlayer level 24).
- **No automatic advance:** When a track finishes, the player does not move to the next track automatically. The user must press the right button to select the next track, and then the middle button to play it.
- **No persistent state:** The volume and the last selected track are not saved. The player restarts at volume 50 and track 1.
- **Display:** The OLED is 128×64 and monochrome, so pictures are limited to 32×32 black and white.
- **Single-click delay:** Single clicks take effect about 350 ms after the press, because the firmware waits to rule out a double-click.
- **Power:** The DFPlayer and speaker draw current spikes during playback. If the board resets during playback, use a separate 5 V supply for the DFPlayer, with its GND connected to the ESP32 GND.
- **No hardware MP3 decoder:** The ESP32-WROOM-32 has no MP3 decoder and no PSRAM, so MP3 decoding is done by the DFPlayer module.

## 16. Future Improvements

- Advance to the next track automatically when the DFPlayer reports that a track has finished.
- Limit the volume to 80 in firmware, to prevent distortion.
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
5. nlohmann. *JSON for Modern C++*. https://github.com/nlohmann/json
6. ThrowTheSwitch. *Unity Test Framework*. https://github.com/ThrowTheSwitch/Unity
7. PlatformIO. *PlatformIO Core Documentation*. https://docs.platformio.org/
8. cppcheck. *Static Analysis Tool for C/C++*. https://cppcheck.sourceforge.io/

### Acknowledgements

- Packt Publishing and the author of *Developing IoT Projects with ESP32, 2nd Edition*, whose project design this work adapts.
- The open-source communities behind ESP-IDF, FreeRTOS, nlohmann/json, Unity, PlatformIO, and cppcheck.
- [Instructor name], for guidance on the laboratory requirements.

The MP3 files used for playback are not included in this repository.
