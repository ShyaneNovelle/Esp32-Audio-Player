#include "esp_err.h"
#include "esp_log.h"
#include "esp_spiffs.h"
#include "AppAudio.hpp"
#include "AppButton.hpp"
#include "AppNav.hpp"
#include "AppUi.hpp"

static const char *TAG = "audio_player";

namespace {

app::AppNav m_app_nav;
app::AppButton m_app_btn;
app::AppAudio m_app_audio;
app::AppUi m_app_ui;

esp_err_t mountStorage() {
  esp_vfs_spiffs_conf_t conf = {
      .base_path = "/spiffs",
      .partition_label = "storage",
      .max_files = 5,
      .format_if_mount_failed = false,
  };
  return esp_vfs_spiffs_register(&conf);
}

}  // namespace

extern "C" void app_main(void) {
  if (mountStorage() != ESP_OK) {
    ESP_LOGE(TAG, "Storage mount failed");
    return;
  }
  if (!m_app_nav.init()) {
    return;
  }
  ESP_LOGI(TAG, "Animals loaded: %d", m_app_nav.count());

  m_app_btn.init();
  m_app_audio.init();
  m_app_ui.init(&m_app_btn, &m_app_audio, &m_app_nav);  // works with or without the OLED
  m_app_ui.start();
  ESP_LOGI(TAG, "Ready. Use the buttons to control playback.");
}