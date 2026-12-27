#include <ArduinoJson.h>
#include <SPIFFS.h>
#include <string>

#include "ecu_onewire_temperature.h"
#include "onewire_helper.h"
#include "sensesp_onewire/onewire_temperature.h"

void add_onewire_temp(sensesp::onewire::DallasTemperatureSensors* dts,
                      unsigned int read_delay, const char* base_name,
                      const char* signal_k_path, const char* human_label,
                      int sensor_sort, int linear_sort, int sk_sort,
                      bool persist_address) {
  const std::string onewire_cfg = std::string("/") + base_name + "/oneWire";
  auto* sensor = ecu_common::addOneWireTemperature(
      dts, read_delay, base_name, signal_k_path, human_label, sensor_sort,
      linear_sort, sk_sort);

  if (!persist_address) {
    return;
  }

  JsonDocument current;
  JsonObject current_object = current.to<JsonObject>();
  if (sensor->to_json(current_object) && current["found"].as<bool>()) {
    const String address = current["address"].as<String>();
    String filename;
    bool saved = sensor->save() &&
        sensor->find_config_file(onewire_cfg.c_str(), filename);
    if (saved) {
      File file = SPIFFS.open(filename, "r");
      JsonDocument stored;
      saved = file && !deserializeJson(stored, file) &&
          stored["address"].as<String>() == address;
      if (file) {
        file.close();
      }
    }
    if (saved) {
      ESP_LOGI("TemperatureSensors",
               "Assigned %s to %s; verify the physical location",
               address.c_str(), human_label);
    } else {
      ESP_LOGE("TemperatureSensors",
               "Failed to persist address for %s", human_label);
    }
  }
}
