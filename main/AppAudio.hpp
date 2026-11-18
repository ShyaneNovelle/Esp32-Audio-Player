#pragma once
#include <atomic>
#include <cstdlib>
#include <string>
#include "driver/uart.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

namespace app {

enum class eAudioEvent {
  PLAYING,
  STOPPED
};

class AppAudio {
public:
  // false: simulated playback, for testing without the DFPlayer
  // true:  control a DFPlayer Mini over UART2 (needs the SD card)
  static constexpr bool USE_DFPLAYER = true;

  // true: print every 10-byte frame received from the DFPlayer (debugging)
  static constexpr bool LOG_FRAMES = false;

  // Creates the event queue and starts the backend task
  void init() {
    m_event_queue = xQueueCreate(10, sizeof(eAudioEvent));
    if (USE_DFPLAYER) {
      dfpInit();
      xTaskCreate(dfpRxTask, "dfp_rx", 3072, this, 2, nullptr);
    } else {
      xTaskCreate(simTask, "sim_audio", 3072, this, 2, nullptr);
    }
  }

  QueueHandle_t getEventQueue() const { return m_event_queue; }

  // Sets mute on or off, or toggles it. Returns the level to show (0 while muted).
  uint8_t mute(bool m, bool toggle = false) {
    m_muted = toggle ? !m_muted : m;
    ESP_LOGI(TAG, "Mute: %s", m_muted ? "ON" : "OFF");
    applyVolume();
    return m_muted ? 0 : m_vol;
  }

  uint8_t volumeUp() {
    if (m_vol < 100) m_vol += 10;
    ESP_LOGI(TAG, "Volume: %d", m_vol);
    applyVolume();
    return m_vol;
  }

  uint8_t volumeDown() {
    if (m_vol > 0) m_vol -= 10;
    ESP_LOGI(TAG, "Volume: %d", m_vol);
    applyVolume();
    return m_vol;
  }

  bool isMuted() const { return m_muted; }
  uint8_t volume() const { return m_vol; }

  // Plays, pauses, or resumes. filename is from info.json, such as "0001.mp3".
  void togglePlay(const std::string &filename) {
    State s = m_state.load();

    if (s == State::PLAYING) {
      backendPause();
      m_state = State::PAUSED;
      ESP_LOGI(TAG, "Pause");
      sendEvent(eAudioEvent::STOPPED);
      return;
    }

    if (s == State::PAUSED && filename == m_loaded) {
      backendResume();
      m_state = State::PLAYING;
      ESP_LOGI(TAG, "Resume");
      sendEvent(eAudioEvent::PLAYING);
      return;
    }

    // Idle, or paused on a different file: start the selected file from the beginning
    if (!backendPlay(filename)) {
      return;
    }
    m_loaded = filename;
    m_elapsed_ms = 0;
    m_state = State::PLAYING;
    sendEvent(eAudioEvent::PLAYING);
  }

private:
  enum class State { IDLE, PLAYING, PAUSED };

  static constexpr const char *TAG = "AppAudio";
  static constexpr uart_port_t UART_PORT = UART_NUM_2;
  static constexpr int TX_PIN = 16;  // to DFPlayer PX (RX), optionally through a 1k ohm resistor
  static constexpr int RX_PIN = 17;  // from DFPlayer TX
  static constexpr uint32_t TICK_MS = 10;
  static constexpr uint32_t SIMULATED_MS = 4000;

  std::atomic<State> m_state{State::IDLE};
  std::atomic<uint32_t> m_elapsed_ms{0};
  std::string m_loaded;
  uint8_t m_vol = 50;
  bool m_muted = false;
  QueueHandle_t m_event_queue = nullptr;

  void sendEvent(eAudioEvent e) { xQueueSend(m_event_queue, &e, 0); }

  // ---- Backend: the only code that talks to the audio hardware ----

  bool backendPlay(const std::string &file) {
    if (!USE_DFPLAYER) {
      ESP_LOGI(TAG, "Playing %s (simulated, %u ms)", file.c_str(), (unsigned)SIMULATED_MS);
      return true;
    }
    uint16_t track = static_cast<uint16_t>(std::atoi(file.c_str()));
    if (track == 0) {
      ESP_LOGE(TAG, "'%s' has no track number. Use names like 0001.mp3", file.c_str());
      return false;
    }
    ESP_LOGI(TAG, "Playing %s (track %u)", file.c_str(), track);
    sendCommand(0x12, track);  // play file N from the mp3 folder
    return true;
  }

  void backendPause() {
    if (USE_DFPLAYER) sendCommand(0x0E, 0);
  }

  void backendResume() {
    if (USE_DFPLAYER) sendCommand(0x0D, 0);
  }

  void backendSetVolume(uint8_t level) {
    if (USE_DFPLAYER) sendCommand(0x06, level);
  }

  // The DFPlayer takes 0 to 30, so our 0 to 100 scale is mapped onto that range.
  // It has no mute command, so mute is sent as volume 0.
  void applyVolume() {
    uint8_t dfp = m_muted ? 0 : static_cast<uint8_t>((m_vol * 30 + 50) / 100);
    backendSetVolume(dfp);
  }

  // Sends a 10-byte command: start, version, length, command, feedback,
  // parameter (2 bytes), checksum (2 bytes), end.
  void sendCommand(uint8_t cmd, uint16_t param) {
    uint8_t f[10] = {0x7E, 0xFF, 0x06, cmd, 0x00,
                     static_cast<uint8_t>(param >> 8),
                     static_cast<uint8_t>(param & 0xFF),
                     0, 0, 0xEF};
    uint16_t sum = 0xFF + 0x06 + cmd + 0x00 + f[5] + f[6];
    uint16_t chk = static_cast<uint16_t>(0 - sum);
    f[7] = static_cast<uint8_t>(chk >> 8);
    f[8] = static_cast<uint8_t>(chk & 0xFF);
    uart_write_bytes(UART_PORT, reinterpret_cast<const char *>(f), sizeof(f));
  }

  void dfpInit() {
    uart_config_t cfg = {};
    cfg.baud_rate = 9600;
    cfg.data_bits = UART_DATA_8_BITS;
    cfg.parity = UART_PARITY_DISABLE;
    cfg.stop_bits = UART_STOP_BITS_1;
    cfg.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    cfg.source_clk = UART_SCLK_DEFAULT;
    ESP_ERROR_CHECK(uart_driver_install(UART_PORT, 256, 256, 0, nullptr, 0));
    ESP_ERROR_CHECK(uart_param_config(UART_PORT, &cfg));
    ESP_ERROR_CHECK(uart_set_pin(UART_PORT, TX_PIN, RX_PIN,
                                 UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));

    vTaskDelay(pdMS_TO_TICKS(2000));  // the DFPlayer needs time after power-up
    sendCommand(0x09, 0x0002);        // use the SD card as the source
    vTaskDelay(pdMS_TO_TICKS(500));
    applyVolume();
  }

  // Reads 10-byte frames from the DFPlayer and handles the ones we care about
  static void dfpRxTask(void *param) {
    AppAudio *self = static_cast<AppAudio *>(param);
    uint8_t frame[10];
    int n = 0;
    while (true) {
      uint8_t b;
      if (uart_read_bytes(UART_PORT, &b, 1, pdMS_TO_TICKS(100)) != 1) {
        continue;
      }
      if (n == 0) {
        if (b == 0x7E) frame[n++] = b;  // wait for the start byte
        continue;
      }
      frame[n++] = b;
      if (n == 10) {
        n = 0;
        if (LOG_FRAMES) {
          ESP_LOG_BUFFER_HEX(TAG, frame, sizeof(frame));
        }
        if (frame[9] == 0xEF) {
          self->handleDfpFrame(frame);
        }
      }
    }
  }

    void handleDfpFrame(const uint8_t *f) {
    switch (f[3]) {
      case 0x3D:  // the current file finished
        if (m_state.load() == State::PLAYING) {
          m_state = State::IDLE;
          ESP_LOGI(TAG, "Finished");
          sendEvent(eAudioEvent::STOPPED);
        }
        break;
      case 0x3F:  // module started and found the SD card
        ESP_LOGI(TAG, "DFPlayer online");
        break;
      case 0x40:  // module reported an error; the code is in the low parameter byte
        switch (f[6]) {
          case 1:
            ESP_LOGW(TAG, "DFPlayer: card not found. Insert the SD card with folder mp3");
            break;
          case 2:
            ESP_LOGW(TAG, "DFPlayer: module is sleeping");
            break;
          case 3:
            ESP_LOGE(TAG, "DFPlayer: serial command error");
            break;
          case 4:
            ESP_LOGE(TAG, "DFPlayer: checksum mismatch");
            break;
          case 5:
            ESP_LOGW(TAG, "DFPlayer: track number is out of range");
            break;
          case 6:
            ESP_LOGW(TAG, "DFPlayer: file not found on the card");
            break;
          default:
            ESP_LOGE(TAG, "DFPlayer: error code %u", f[6]);
            break;
        }
        break;
      default:
        break;
    }
  }

  // Simulated playback, used when USE_DFPLAYER is false
  static void simTask(void *param) {
    AppAudio *self = static_cast<AppAudio *>(param);
    while (true) {
      if (self->m_state.load() == State::PLAYING) {
        self->m_elapsed_ms += TICK_MS;
        if (self->m_elapsed_ms.load() >= SIMULATED_MS) {
          self->m_state = State::IDLE;
          ESP_LOGI(TAG, "Finished (simulated)");
          self->sendEvent(eAudioEvent::STOPPED);
        }
      }
      vTaskDelay(pdMS_TO_TICKS(TICK_MS));
    }
  }
};

}  // namespace app