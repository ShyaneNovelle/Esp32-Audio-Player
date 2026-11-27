#pragma once
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

namespace app {

enum class eBtnEvent {
  L_PRESSED,
  L_RELEASED,
  M_CLICK,
  M_DCLICK,
  R_PRESSED,
  R_RELEASED
};

class AppButton {
public:
  // Creates the event queue, configures the pins, and starts the polling task
  void init() {
    m_event_queue = xQueueCreate(10, sizeof(eBtnEvent));

    gpio_config_t io = {};
    io.mode = GPIO_MODE_INPUT;
    io.pull_up_en = GPIO_PULLUP_ENABLE;
    io.pin_bit_mask = (1ULL << LEFT_PIN) | (1ULL << MID_PIN) | (1ULL << RIGHT_PIN);
    ESP_ERROR_CHECK(gpio_config(&io));

    xTaskCreate(pollTask, "btn_poll", 3072, this, 4, nullptr);
  }

  QueueHandle_t getEventQueue() const { return m_event_queue; }

private:
  static constexpr gpio_num_t LEFT_PIN = GPIO_NUM_13;
  static constexpr gpio_num_t MID_PIN = GPIO_NUM_14;
  static constexpr gpio_num_t RIGHT_PIN = GPIO_NUM_27;
  static constexpr uint32_t DEBOUNCE_MS = 30;
  static constexpr uint32_t DOUBLE_CLICK_MS = 350;

  struct Pin {
    gpio_num_t gpio = GPIO_NUM_NC;
    bool stable = false;         // debounced state, true while pressed
    bool last = false;           // last raw reading
    uint32_t changedMs = 0;      // when the raw reading last changed
  };

  Pin m_left{LEFT_PIN, false, false, 0};
  Pin m_mid{MID_PIN, false, false, 0};
  Pin m_right{RIGHT_PIN, false, false, 0};
  bool m_mid_pending = false;
  uint32_t m_mid_first_ms = 0;
  QueueHandle_t m_event_queue = nullptr;

  static uint32_t nowMs() {
    return static_cast<uint32_t>(esp_timer_get_time() / 1000);
  }

  // Returns +1 when a press starts, -1 when it ends, 0 otherwise
  static int edge(Pin &p, uint32_t now) {
    bool raw = (gpio_get_level(p.gpio) == 0);  // pressed = pulled to GND
    if (raw != p.last) {
      p.last = raw;
      p.changedMs = now;
    }
    if (raw != p.stable && now - p.changedMs >= DEBOUNCE_MS) {
      p.stable = raw;
      return raw ? 1 : -1;
    }
    return 0;
  }

  void post(eBtnEvent evt) { xQueueSend(m_event_queue, &evt, 0); }

  void poll() {
    uint32_t now = nowMs();

    int e = edge(m_left, now);
    if (e == 1) post(eBtnEvent::L_PRESSED);
    if (e == -1) post(eBtnEvent::L_RELEASED);

    e = edge(m_right, now);
    if (e == 1) post(eBtnEvent::R_PRESSED);
    if (e == -1) post(eBtnEvent::R_RELEASED);

    if (edge(m_mid, now) == 1) {
      if (m_mid_pending) {
        m_mid_pending = false;
        post(eBtnEvent::M_DCLICK);
      } else {
        m_mid_pending = true;
        m_mid_first_ms = now;
      }
    }
    // No second press within the window, so it was a single click
    if (m_mid_pending && now - m_mid_first_ms >= DOUBLE_CLICK_MS) {
      m_mid_pending = false;
      post(eBtnEvent::M_CLICK);
    }
  }

  static void pollTask(void *param) {
    AppButton *self = static_cast<AppButton *>(param);
    while (true) {
      self->poll();
      vTaskDelay(pdMS_TO_TICKS(10));  // 5 ms rounds down to 0 ticks at 100 Hz
    }
  }
};

}  // namespace app