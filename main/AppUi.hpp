#pragma once
#include <cctype>
#include <cstdio>
#include <cstring>
#include <string>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "AppAudio.hpp"
#include "AppButton.hpp"
#include "AppNav.hpp"
#include "OledDisplay.hpp"

namespace app {

// Owns the OLED screen. Button events change the UI state and call
// AppNav / AppAudio. Audio events update the Play/Pause label.
// Works without the OLED: the controls still run and log to the serial monitor.
class AppUi {
public:
  // Call after the button, audio, and nav objects are initialized
  void init(AppButton *button, AppAudio *audio, AppNav *nav) {
    m_button = button;
    m_audio = audio;
    m_nav = nav;
    m_lock = xSemaphoreCreateMutex();
    m_has_screen = m_oled.init();
    if (!m_has_screen) {
      ESP_LOGW(TAG, "OLED not found: running without the screen");
    }
    m_dirty = true;
  }

  // Starts the button, audio, and screen-refresh tasks
  void start() {
    xTaskCreate(buttonEventTask, "btn_evt", 4096, this, 3, nullptr);
    xTaskCreate(audioEventTask, "audio_evt", 3072, this, 3, nullptr);
    xTaskCreate(uiTask, "ui", 4096, this, 2, nullptr);
  }

private:
  static constexpr const char *TAG = "AppUi";

  // Controls that can show a pressed state
  enum Ctl : uint8_t { PREV, NEXT, VOL_DOWN, VOL_UP, CTL_COUNT };

  struct Glyph {
    char c;
    uint8_t col[5];  // 5 columns, bit 0 is the top row
  };

  // Built-in 5x7 font: space, digits, uppercase letters, and a few symbols
  static constexpr Glyph FONT[] = {
      {' ', {0x00, 0x00, 0x00, 0x00, 0x00}},
      {'+', {0x08, 0x08, 0x3E, 0x08, 0x08}},
      {'-', {0x08, 0x08, 0x08, 0x08, 0x08}},
      {'.', {0x00, 0x60, 0x60, 0x00, 0x00}},
      {'/', {0x20, 0x10, 0x08, 0x04, 0x02}},
      {'0', {0x3E, 0x51, 0x49, 0x45, 0x3E}},
      {'1', {0x00, 0x42, 0x7F, 0x40, 0x00}},
      {'2', {0x42, 0x61, 0x51, 0x49, 0x46}},
      {'3', {0x21, 0x41, 0x45, 0x4B, 0x31}},
      {'4', {0x18, 0x14, 0x12, 0x7F, 0x10}},
      {'5', {0x27, 0x45, 0x45, 0x45, 0x39}},
      {'6', {0x3C, 0x4A, 0x49, 0x49, 0x30}},
      {'7', {0x01, 0x71, 0x09, 0x05, 0x03}},
      {'8', {0x36, 0x49, 0x49, 0x49, 0x36}},
      {'9', {0x06, 0x49, 0x49, 0x29, 0x1E}},
      {':', {0x00, 0x36, 0x36, 0x00, 0x00}},
      {'<', {0x08, 0x14, 0x22, 0x41, 0x00}},
      {'>', {0x00, 0x41, 0x22, 0x14, 0x08}},
      {'?', {0x02, 0x01, 0x51, 0x09, 0x06}},
      {'A', {0x7E, 0x11, 0x11, 0x11, 0x7E}},
      {'B', {0x7F, 0x49, 0x49, 0x49, 0x36}},
      {'C', {0x3E, 0x41, 0x41, 0x41, 0x22}},
      {'D', {0x7F, 0x41, 0x41, 0x22, 0x1C}},
      {'E', {0x7F, 0x49, 0x49, 0x49, 0x41}},
      {'F', {0x7F, 0x09, 0x09, 0x09, 0x01}},
      {'G', {0x3E, 0x41, 0x49, 0x49, 0x7A}},
      {'H', {0x7F, 0x08, 0x08, 0x08, 0x7F}},
      {'I', {0x00, 0x41, 0x7F, 0x41, 0x00}},
      {'J', {0x20, 0x40, 0x41, 0x3F, 0x01}},
      {'K', {0x7F, 0x08, 0x14, 0x22, 0x41}},
      {'L', {0x7F, 0x40, 0x40, 0x40, 0x40}},
      {'M', {0x7F, 0x02, 0x0C, 0x02, 0x7F}},
      {'N', {0x7F, 0x04, 0x08, 0x10, 0x7F}},
      {'O', {0x3E, 0x41, 0x41, 0x41, 0x3E}},
      {'P', {0x7F, 0x09, 0x09, 0x09, 0x06}},
      {'Q', {0x3E, 0x41, 0x51, 0x21, 0x5E}},
      {'R', {0x7F, 0x09, 0x19, 0x29, 0x46}},
      {'S', {0x46, 0x49, 0x49, 0x49, 0x31}},
      {'T', {0x01, 0x01, 0x7F, 0x01, 0x01}},
      {'U', {0x3F, 0x40, 0x40, 0x40, 0x3F}},
      {'V', {0x1F, 0x20, 0x40, 0x20, 0x1F}},
      {'W', {0x3F, 0x40, 0x38, 0x40, 0x3F}},
      {'X', {0x63, 0x14, 0x08, 0x14, 0x63}},
      {'Y', {0x07, 0x08, 0x70, 0x08, 0x07}},
      {'Z', {0x61, 0x51, 0x49, 0x45, 0x43}},
  };

  class ScopedLock {
  public:
    explicit ScopedLock(SemaphoreHandle_t h) : m_h(h) { xSemaphoreTake(m_h, portMAX_DELAY); }
    ~ScopedLock() { xSemaphoreGive(m_h); }
  private:
    SemaphoreHandle_t m_h;
  };

  OledDisplay m_oled;
  AppButton *m_button = nullptr;
  AppAudio *m_audio = nullptr;
  AppNav *m_nav = nullptr;
  SemaphoreHandle_t m_lock = nullptr;
  bool m_has_screen = false;      // false when the OLED did not respond
  bool m_playlist_active = true;  // false means the volume control has focus
  bool m_playing = false;
  bool m_dirty = true;
  bool m_pressed[CTL_COUNT] = {};
  uint8_t m_image[128] = {};      // current 32x32 picture, 1 bit per pixel
  bool m_has_image = false;       // false when the picture file is missing
  int m_img_pos = -1;             // which track m_image currently holds

  // ---- Drawing helpers ----
  static const uint8_t *glyphFor(char c) {
    for (const Glyph &g : FONT) {
      if (g.c == c) return g.col;
    }
    return FONT[0].col;  // unknown characters are drawn as a space
  }

  void fillRect(int x, int y, int w, int h, bool on) {
    for (int j = 0; j < h; j++) {
      for (int i = 0; i < w; i++) {
        m_oled.setPixel(x + i, y + j, on);
      }
    }
  }

  void drawFrame(int x, int y, int w, int h, bool on) {
    fillRect(x, y, w, 1, on);
    fillRect(x, y + h - 1, w, 1, on);
    fillRect(x, y, 1, h, on);
    fillRect(x + w - 1, y, 1, h, on);
  }

  // Draws only the lit pixels of each character, in color "on"
  void drawText(int x, int y, const char *text, int scale, bool on) {
    for (const char *p = text; *p; p++) {
      const uint8_t *col = glyphFor((char)toupper((unsigned char)*p));
      for (int cx = 0; cx < 5; cx++) {
        for (int cy = 0; cy < 7; cy++) {
          if (col[cx] & (1 << cy)) {
            fillRect(x + cx * scale, y + cy * scale, scale, scale, on);
          }
        }
      }
      x += 6 * scale;
    }
  }

  void drawCentered(int x, int y, int w, int h, const char *text, int scale, bool on) {
    int len = (int)strlen(text);
    int tw = len > 0 ? len * 6 * scale - scale : 0;
    int th = 7 * scale;
    drawText(x + (w - tw) / 2, y + (h - th) / 2, text, scale, on);
  }

  // An active control is filled white with black text, like the PDF's focus color
  void drawButton(int x, int y, int w, int h, const char *label, bool active) {
    if (active) {
      fillRect(x, y, w, h, true);
    } else {
      drawFrame(x, y, w, h, true);
    }
    drawCentered(x, y, w, h, label, 1, !active);
  }

  // Reads the 128-byte picture for a track from the storage partition
  bool loadImage(const std::string &name) {
    if (name.empty()) return false;
    FILE *f = fopen(("/spiffs/" + name).c_str(), "rb");
    if (f == nullptr) {
      ESP_LOGW(TAG, "Picture not found: %s", name.c_str());
      return false;
    }
    size_t n = fread(m_image, 1, sizeof(m_image), f);
    fclose(f);
    return n == sizeof(m_image);
  }

  // Draws a 32x32 picture. Each row is 4 bytes, most significant bit on the left.
  // A set bit is a lit pixel.
  void drawBitmap32(int x, int y, const uint8_t *bmp) {
    for (int row = 0; row < 32; row++) {
      for (int col = 0; col < 32; col++) {
        bool on = (bmp[row * 4 + col / 8] & (0x80 >> (col % 8))) != 0;
        m_oled.setPixel(x + col, y + row, on);
      }
    }
  }

  // ---- Screen layout (128x64) ----
  void drawTopRow() {
    const int bx = 20, by = 1, bw = 88, bh = 10;
    bool volActive = !m_playlist_active;
    bool muted = m_audio->isMuted();

    drawButton(0, 0, 16, 12, "-", m_pressed[VOL_DOWN]);
    drawButton(112, 0, 16, 12, "+", m_pressed[VOL_UP]);

    if (volActive) fillRect(bx, by, bw, bh, true);
    else           drawFrame(bx, by, bw, bh, true);

    int inner = bw - 4;
    int level = muted ? 0 : (m_audio->volume() * inner) / 100;
    fillRect(bx + 2, by + 2, level, bh - 4, !volActive);

    if (muted) {
      drawCentered(bx, by, bw, bh, "MUTE", 1, !volActive);
    }
  }

  void drawMiddle() {
    if (m_has_image) {
      drawBitmap32(0, 16, m_image);
    } else {
      // Placeholder when the picture file is missing
      drawFrame(0, 16, 32, 32, true);
      drawCentered(0, 16, 32, 32, "?", 2, true);
    }

    // Short names use the large font; longer names use the small font so they fit
    const char *name = m_nav->getCurrent().music.c_str();
    int nameScale = strlen(name) <= 7 ? 2 : 1;
    drawText(40, 20, name, nameScale, true);

    char pos[32];
    snprintf(pos, sizeof(pos), "%d / %d", m_nav->position() + 1, m_nav->count());
    drawText(40, 42, pos, 1, true);
  }

  void drawBottomRow() {
    drawButton(0, 52, 20, 12, "<", m_pressed[PREV]);
    drawButton(36, 52, 56, 12, m_playing ? "PAUSE" : "PLAY", m_playlist_active);
    drawButton(108, 52, 20, 12, ">", m_pressed[NEXT]);
  }

  void render() {
    // Reload the picture only when the track changed
    if (m_img_pos != m_nav->position()) {
      m_img_pos = m_nav->position();
      m_has_image = loadImage(m_nav->getCurrent().image);
    }
    m_oled.clear(false);
    drawTopRow();
    drawMiddle();
    drawBottomRow();
    m_oled.flush();
  }

  // Serial summary of the current state, used when there is no screen
  void logStatus() {
    ESP_LOGI(TAG, "Track: %s (%d/%d) | focus: %s | volume: %d%s | %s",
             m_nav->getCurrent().music.c_str(), m_nav->position() + 1, m_nav->count(),
             m_playlist_active ? "playlist" : "volume", m_audio->volume(),
             m_audio->isMuted() ? " (muted)" : "",
             m_playing ? "playing" : "stopped");
  }

  // ---- Event handling (same mapping as the PDF) ----
  void handleButtonEvent(eBtnEvent evt) {
    ScopedLock lock(m_lock);
    switch (evt) {
      case eBtnEvent::M_DCLICK:
        m_playlist_active = !m_playlist_active;
        ESP_LOGI(TAG, "Focus: %s", m_playlist_active ? "playlist" : "volume");
        break;
      case eBtnEvent::M_CLICK:
        if (m_playlist_active) {
          m_audio->togglePlay(m_nav->getCurrent().audio);
        } else {
          m_audio->mute(false, true);
        }
        break;
      case eBtnEvent::L_PRESSED:
        m_pressed[m_playlist_active ? PREV : VOL_DOWN] = true;
        break;
      case eBtnEvent::L_RELEASED:
        m_pressed[PREV] = false;
        m_pressed[VOL_DOWN] = false;
        if (m_playlist_active) {
          m_nav->prev();
        } else {
          m_audio->volumeDown();
        }
        break;
      case eBtnEvent::R_PRESSED:
        m_pressed[m_playlist_active ? NEXT : VOL_UP] = true;
        break;
      case eBtnEvent::R_RELEASED:
        m_pressed[NEXT] = false;
        m_pressed[VOL_UP] = false;
        if (m_playlist_active) {
          m_nav->next();
        } else {
          m_audio->volumeUp();
        }
        break;
    }
    m_dirty = true;

    // Without a screen, print the state. Playlist M_CLICK is left to handleAudioEvent,
    // so the line shows the new playing state.
    if (!m_has_screen && evt != eBtnEvent::L_PRESSED && evt != eBtnEvent::R_PRESSED &&
        !(evt == eBtnEvent::M_CLICK && m_playlist_active)) {
      logStatus();
    }
  }

  void handleAudioEvent(eAudioEvent evt) {
    ScopedLock lock(m_lock);
    m_playing = (evt == eAudioEvent::PLAYING);
    m_dirty = true;
    if (!m_has_screen) {
      logStatus();
    }
  }

  // ---- Tasks ----
  static void buttonEventTask(void *param) {
    AppUi &ui = *static_cast<AppUi *>(param);
    eBtnEvent evt;
    while (true) {
      if (xQueueReceive(ui.m_button->getEventQueue(), &evt, portMAX_DELAY) == pdTRUE) {
        ui.handleButtonEvent(evt);
      }
    }
  }

  static void audioEventTask(void *param) {
    AppUi &ui = *static_cast<AppUi *>(param);
    eAudioEvent evt;
    while (true) {
      if (xQueueReceive(ui.m_audio->getEventQueue(), &evt, portMAX_DELAY) == pdTRUE) {
        ui.handleAudioEvent(evt);
      }
    }
  }

  // Redraws only when the state changed, and only if the OLED is present
  static void uiTask(void *param) {
    AppUi &ui = *static_cast<AppUi *>(param);
    while (true) {
      if (ui.m_has_screen) {
        ScopedLock lock(ui.m_lock);
        if (ui.m_dirty) {
          ui.render();
          ui.m_dirty = false;
        }
      }
      vTaskDelay(pdMS_TO_TICKS(30));
    }
  }
};

}  // namespace app