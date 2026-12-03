#include <string>

#include <ArduinoJson.h>
#include <SPIFFS.h>

#include "onewire_helper.h"

#include "sensesp/signalk/signalk_metadata.h"
#include "sensesp/signalk/signalk_output.h"
#include "sensesp/transforms/linear.h"
#include "sensesp/ui/config_item.h"
#include "sensesp_onewire/onewire_temperature.h"

using namespace sensesp;
using namespace sensesp::onewire;

void add_onewire_temp(DallasTemperatureSensors* dts, unsigned int read_delay,
                      const char* base_name, const char* signal_k_path,
                      const char* human_label, int sensor_sort,
                      int linear_sort, int sk_sort, bool persist_address) {
  const std::string onewire_cfg = std::string("/") + base_name + "/oneWire";
  const std::string linear_cfg = std::string("/") + base_name + "/linear";
  const std::string sk_cfg = std::string("/") + base_name + "/skPath";

  auto* sensor = new OneWireTemperature(dts, read_delay, onewire_cfg.c_str());

  if (persist_address) {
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
        file.close();
      }
      if (saved) {
        ESP_LOGI("TemperatureSensors", "Assigned %s to %s; verify the physical location",
                 address.c_str(), human_label);
      } else {
        ESP_LOGE("TemperatureSensors", "Failed to persist address for %s", human_label);
      }
    }
  }

  ConfigItem(sensor)
      ->set_title(human_label)
      ->set_description(human_label)
      ->set_sort_order(sensor_sort);

  auto* calibration = new Linear(1.0, 0.0, linear_cfg.c_str());
  ConfigItem(calibration)
      ->set_title((std::string(human_label) + " Calibration").c_str())
      ->set_description((std::string("Calibration for the ") + human_label).c_str())
      ->set_sort_order(linear_sort);

    auto* sk_output = new SKOutputFloat(
            signal_k_path,
            sk_cfg.c_str(),
            new SKMetadata("K", human_label));
  ConfigItem(sk_output)
      ->set_title((std::string(human_label) + " Signal K Path").c_str())
      ->set_description((std::string("Signal K path for the ") + human_label).c_str())
      ->set_sort_order(sk_sort);

  sensor->connect_to(calibration)->connect_to(sk_output);
}
