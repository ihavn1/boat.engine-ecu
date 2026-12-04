#include <memory>
#include <SPIFFS.h>
#include <esp_partition.h>
#include "sensor_config.h"
#include "temperature_sensor_manager.h"
#include "rpm_sensor_manager.h"
#include "engine_hours_manager.h"
#include "sender_calibration_ui.h"
#include "ads1115_diagnostics_ui.h"
#include "filesystem_startup.h"

#include "sensesp_app_builder.h"
#include "sensesp/system/hash.h"
#include "sensesp/system/saveable.h"
#include "secrets.h"

#ifndef WIFI_SSID
#error "WIFI_SSID not defined. Define it in src/secrets.h."
#endif
#ifndef WIFI_PASSWORD
#error "WIFI_PASSWORD not defined. Define it in src/secrets.h."
#endif
#ifndef ADMIN_USER
#error "ADMIN_USER not defined. Define it in src/secrets.h."
#endif
#ifndef ADMIN_PASS
#error "ADMIN_PASS not defined. Define it in src/secrets.h."
#endif
#ifndef AP_SSID
#error "AP_SSID not defined. Define it in src/secrets.h."
#endif
#ifndef AP_PASSWORD
#error "AP_PASSWORD not defined. Define it in src/secrets.h."
#endif
#ifndef OTA_PASSWORD
#error "OTA_PASSWORD not defined. Define it in src/secrets.h."
#endif

static_assert(sizeof(ADMIN_USER) > 1, "ADMIN_USER must not be empty.");
static_assert(sizeof(ADMIN_PASS) > 1, "ADMIN_PASS must not be empty.");
static_assert(sizeof(AP_SSID) > 1 && sizeof(AP_SSID) <= 33,
              "AP_SSID must be between 1 and 32 bytes.");
static_assert(sizeof(AP_PASSWORD) >= 9, "AP_PASSWORD must be at least 8 characters.");
static_assert(sizeof(OTA_PASSWORD) > 1, "OTA_PASSWORD must not be empty.");

using namespace reactesp;
using namespace sensesp;
using namespace BoatEngine;

namespace {
std::unique_ptr<TemperatureSensorManager> temperature_manager;
std::unique_ptr<RPMSensorManager> rpm_manager;
std::unique_ptr<EngineHoursManager> engine_hours_manager;

class EspFilesystemStartupStorage : public FilesystemStartupStorage {
public:
  bool mount() override { return SPIFFS.begin(false); }

  size_t partitionSize() override {
    partition_ = esp_partition_find_first(
        ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr);
    return partition_ == nullptr ? 0 : partition_->size;
  }

  bool readPartition(size_t offset, uint8_t* data, size_t length) override {
    return partition_ != nullptr &&
        esp_partition_read_raw(partition_, offset, data, length) == ESP_OK;
  }

  bool format() override { return SPIFFS.format(); }

private:
  const esp_partition_t* partition_ = nullptr;
};

bool initializeFilesystemSafely() {
  EspFilesystemStartupStorage storage;
  const FilesystemStartupResult result = initializeFilesystem(storage);
  switch (result) {
    case FilesystemStartupResult::Mounted:
      return true;
    case FilesystemStartupResult::FormattedAndMounted:
      ESP_LOGW("EngineECU", "Blank SPIFFS partition formatted and mounted");
      return true;
    case FilesystemStartupResult::PartitionMissing:
      ESP_LOGE("EngineECU", "SPIFFS partition missing or empty");
      break;
    case FilesystemStartupResult::PartitionReadFailed:
      ESP_LOGE("EngineECU", "SPIFFS partition could not be checked; not formatting");
      break;
    case FilesystemStartupResult::PartitionNotBlank:
      ESP_LOGE("EngineECU", "SPIFFS mount failed and partition is not blank; not formatting");
      break;
    case FilesystemStartupResult::FormatFailed:
      ESP_LOGE("EngineECU", "Blank SPIFFS partition could not be formatted");
      break;
    case FilesystemStartupResult::MountAfterFormatFailed:
      ESP_LOGE("EngineECU", "SPIFFS mount failed after formatting a blank partition");
      break;
  }
  ESP_LOGE("EngineECU", "Startup halted; sensor and engine-hours tracking unavailable");
  return false;
}

// SensESP constructs its HTTP authenticator while loading the saved config.
bool initializeHttpAuth() {
  const String config_path = "/system/httpserver";
  FileSystemSaveable config(config_path);
  String existing_path;
  if (config.find_config_file(config_path, existing_path)) {
    return true;
  }

  JsonDocument doc;
  doc["auth_required"] = true;
  doc["username"] = ADMIN_USER;
  const String realm = "Login required for " + SensESPBaseApp::get_hostname();
  doc["ha1"] = MD5(String(ADMIN_USER) + ":" + realm + ":" + ADMIN_PASS);

  const String path = String("/") + Base64Sha1(config_path);
  File file = SPIFFS.open(path, "w");
  if (!file) {
    ESP_LOGE("EngineECU", "Failed to create HTTP authentication configuration");
    return false;
  }
  const size_t written = serializeJson(doc, file);
  const bool failed = written == 0 || file.getWriteError();
  file.close();
  if (failed) {
    SPIFFS.remove(path);
    ESP_LOGE("EngineECU", "Failed to write HTTP authentication configuration");
    return false;
  }
  return true;
}
}

void setup() {
  SetupLogging();

  // SensESP's constructor mounts with format-on-failure; pre-mount safely.
  if (!initializeFilesystemSafely()) {
    while (true) {
      delay(1000);
    }
  }

  // Create the global SensESPApp() object.
  SensESPAppBuilder builder;
  builder.set_hostname(AP_SSID);
  if (!initializeHttpAuth()) {
    abort();
  }
  builder.set_wifi_client(WIFI_SSID, WIFI_PASSWORD);
  builder.set_wifi_access_point(AP_SSID, AP_PASSWORD);
  builder.enable_ota(OTA_PASSWORD);
  sensesp_app = builder.get_app();

  setupSenderCalibrationConfiguration();
  setupAds1115Diagnostics();

  // Initialize Temperature Sensor Manager
  // All temperature sensors share the same OneWire bus
  temperature_manager.reset(new TemperatureSensorManager(
      BoatSensorConfig::ONEWIRE_PIN,
      BoatSensorConfig::TEMPERATURE_READ_DELAY_MS
  ));
  temperature_manager->setupSensors();

  // Initialize RPM Sensor Manager
  rpm_manager.reset(new RPMSensorManager(
      BoatSensorConfig::RPM_PIN,
      BoatSensorConfig::RPM_READ_DELAY_MS,
      BoatSensorConfig::RPM_MULTIPLIER
  ));
  rpm_manager->setupSensor();

  engine_hours_manager.reset(new EngineHoursManager(rpm_manager->getFrequency()));
  engine_hours_manager->setup();
}

// main program loop
void loop() {
  static auto event_loop = sensesp_app->get_event_loop();
  event_loop->tick();
}
