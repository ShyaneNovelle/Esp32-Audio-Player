#pragma once
#include <fstream>
#include <string>
#include <vector>
#include "esp_log.h"
#include "json.hpp"

namespace app {

struct Animal_t {
  std::string music;
  std::string audio;
  std::string image;
};

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Animal_t, music, audio, image);

class AppNav {
public:
  // Returns false if the metadata file is missing or invalid
  bool init() {
    try {
      std::ifstream fs{"/spiffs/info.json"};
      if (!fs.is_open()) {
        ESP_LOGE(TAG, "/spiffs/info.json not found");
        return false;
      }
      m_animals = nlohmann::json::parse(fs).get<std::vector<Animal_t>>();
    } catch (const nlohmann::json::exception &e) {
      ESP_LOGE(TAG, "info.json error: %s", e.what());
      return false;
    }
    if (m_animals.empty()) {
      ESP_LOGE(TAG, "info.json has no entries");
      return false;
    }
    m_pos = 0;
    return true;
  }

  Animal_t &getCurrent() { return m_animals[m_pos]; }

  Animal_t &next() {
    m_pos = (m_pos + 1) % count();
    return getCurrent();
  }

  Animal_t &prev() {
    m_pos = (m_pos + count() - 1) % count();
    return getCurrent();
  }

  int position() const { return m_pos; }
  int count() const { return static_cast<int>(m_animals.size()); }

private:
  static constexpr const char *TAG = "AppNav";
  std::vector<Animal_t> m_animals;
  int m_pos = 0;
};

}  // namespace app