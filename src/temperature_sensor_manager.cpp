#include "temperature_sensor_manager.h"
#include "onewire_helper.h"
#include "temperature_sensor_startup.h"

#include <SPIFFS.h>
#include <ArduinoJson.h>
#include <vector>

#include "sensesp/system/saveable.h"

namespace BoatEngine {

namespace {
TemperatureAddressState savedAddressState(const BoatSensorConfig::TemperatureSensorDef& sensor) {
    const String path = String("/") + sensor.base_name + "/oneWire";
    sensesp::FileSystemSaveable config(path);
    String filename;
    if (!config.find_config_file(path, filename)) {
        return TemperatureAddressState::Unconfigured;
    }

    File file = SPIFFS.open(filename, "r");
    if (!file) {
        ESP_LOGE("TemperatureSensors", "Cannot read saved address for %s", sensor.human_label);
        return TemperatureAddressState::Invalid;
    }
    JsonDocument doc;
    const DeserializationError error = deserializeJson(doc, file);
    file.close();
    if (error || !doc["address"].is<const char*>()) {
        ESP_LOGE("TemperatureSensors", "Invalid saved address configuration for %s", sensor.human_label);
        return TemperatureAddressState::Invalid;
    }
    const auto state = classifyTemperatureAddress(doc["address"].as<const char*>());
    if (state == TemperatureAddressState::Invalid) {
        ESP_LOGE("TemperatureSensors", "Invalid saved OneWire address for %s", sensor.human_label);
    }
    return state;
}
}

TemperatureSensorManager::TemperatureSensorManager(uint8_t onewire_pin, 
                                                   unsigned int read_delay_ms)
    : dts_(new sensesp::onewire::DallasTemperatureSensors(onewire_pin))
    , read_delay_ms_(read_delay_ms) {
}

void TemperatureSensorManager::setupSensors() {
    const BoatSensorConfig::TemperatureSensorDef* sensors[] = {
        &BoatSensorConfig::COOLANT_TEMP,
        &BoatSensorConfig::SEAWATER_IN_TEMP,
        &BoatSensorConfig::SEAWATER_OUT_TEMP,
        &BoatSensorConfig::ENGINE_ROOM_TEMP
    };
    std::vector<TemperatureAddressState> states;
    for (const auto* sensor : sensors) {
        states.push_back(savedAddressState(*sensor));
    }
    for (const auto index : temperatureSensorStartupOrder(states)) {
        addSensor(*sensors[index], states[index] == TemperatureAddressState::Unconfigured);
    }
}

void TemperatureSensorManager::addSensor(const BoatSensorConfig::TemperatureSensorDef& config,
                                         bool persist_address) {
    add_onewire_temp(
        dts_,
        read_delay_ms_,
        config.base_name,
        config.signal_k_path,
        config.human_label,
        config.sensor_sort_order,
        config.linear_sort_order,
        config.sk_sort_order,
        persist_address
    );
}

} // namespace BoatEngine
