#pragma once
#include <cstring>
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace app {

// Minimal SSD1306 driver for a 128x64 I2C OLED
class OledDisplay {
public:
  static constexpr int WIDTH = 128;
  static constexpr int HEIGHT = 64;

  // Creates the I2C bus, finds the display, and runs the SSD1306 init sequence
  bool init() {
    i2c_master_bus_config_t bus_cfg = {};
    bus_cfg.i2c_port = I2C_NUM_0;
    bus_cfg.sda_io_num = GPIO_NUM_21;
    bus_cfg.scl_io_num = GPIO_NUM_22;
    bus_cfg.clk_source = I2C_CLK_SRC_DEFAULT;
    bus_cfg.glitch_ignore_cnt = 7;
    bus_cfg.flags.enable_internal_pullup = true;
    if (i2c_new_master_bus(&bus_cfg, &m_bus) != ESP_OK) {
      ESP_LOGE(TAG, "Bus init failed");
      return false;
    }

    // Scan every address, retrying up to 10 times so a loose wire can make contact
    for (int attempt = 1; attempt <= 10 && m_addr == 0; attempt++) {
      for (uint8_t addr = 1; addr < 127; addr++) {
        if (i2c_master_probe(m_bus, addr, 20) == ESP_OK) {
          ESP_LOGI(TAG, "Device answered at 0x%02X (attempt %d)", addr, attempt);
          if (addr == 0x3C || addr == 0x3D) {
            m_addr = addr;
          }
        }
      }
      if (m_addr == 0) {
        vTaskDelay(pdMS_TO_TICKS(1000));
      }
    }
    if (m_addr == 0) {
      ESP_LOGE(TAG, "No OLED at 0x3C or 0x3D. Check wiring and power.");
      return false;
    }

    i2c_device_config_t dev_cfg = {};
    dev_cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    dev_cfg.device_address = m_addr;
    dev_cfg.scl_speed_hz = 400000;
    if (i2c_master_bus_add_device(m_bus, &dev_cfg, &m_dev) != ESP_OK) {
      ESP_LOGE(TAG, "Device add failed");
      return false;
    }

    for (uint8_t c : INIT_SEQ) {
      if (!writeCommand(c)) {
        ESP_LOGE(TAG, "No ACK from 0x%02X during init", m_addr);
        return false;
      }
    }

    clear(false);
    flush();
    ESP_LOGI(TAG, "OLED initialized at 0x%02X", m_addr);
    return true;
  }

  void clear(bool on) { memset(m_fb, on ? 0xFF : 0x00, sizeof(m_fb)); }

  void setPixel(int x, int y, bool on) {
    if (x < 0 || x >= WIDTH || y < 0 || y >= HEIGHT) return;
    uint8_t mask = 1u << (y & 7);
    uint8_t &b = m_fb[(y >> 3) * WIDTH + x];
    if (on) b |= mask;
    else    b &= ~mask;
  }

  // Sends the whole framebuffer to the display
  void flush() {
    writeCommand(0x21);  // column address range
    writeCommand(0);
    writeCommand(WIDTH - 1);
    writeCommand(0x22);  // page address range
    writeCommand(0);
    writeCommand(HEIGHT / 8 - 1);

    m_tx[0] = 0x40;      // control byte: data follows
    memcpy(&m_tx[1], m_fb, sizeof(m_fb));
    i2c_master_transmit(m_dev, m_tx, sizeof(m_tx), 100);
  }

private:
  static constexpr const char *TAG = "OledDisplay";

  // Standard SSD1306 setup for 128x64 with the charge pump on
  static constexpr uint8_t INIT_SEQ[] = {
      0xAE,        // display off
      0xD5, 0x80,  // clock divide ratio
      0xA8, 0x3F,  // multiplex: 64 rows
      0xD3, 0x00,  // display offset
      0x40,        // start line 0
      0x8D, 0x14,  // charge pump on
      0x20, 0x00,  // horizontal addressing mode
      0xA1,        // segment remap (orientation)
      0xC8,        // COM scan direction (orientation)
      0xDA, 0x12,  // COM pin configuration for 128x64
      0x81, 0xCF,  // contrast
      0xD9, 0xF1,  // pre-charge period
      0xDB, 0x40,  // VCOMH deselect level
      0xA4,        // show RAM contents
      0xA6,        // normal, not inverted
      0x2E,        // scrolling off
      0xAF,        // display on
  };

  i2c_master_bus_handle_t m_bus = nullptr;
  i2c_master_dev_handle_t m_dev = nullptr;
  uint8_t m_addr = 0;  // set by init() when the scan finds 0x3C or 0x3D
  uint8_t m_fb[WIDTH * HEIGHT / 8] = {};
  uint8_t m_tx[1 + WIDTH * HEIGHT / 8] = {};

  // Control byte 0x00 means the next byte is a command
  bool writeCommand(uint8_t c) {
    uint8_t buf[2] = {0x00, c};
    return i2c_master_transmit(m_dev, buf, sizeof(buf), 100) == ESP_OK;
  }
};

}  // namespace app