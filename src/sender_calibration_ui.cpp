#include "sender_calibration_ui.h"

#include <ArduinoJson.h>
#include <SPIFFS.h>

#include "sender_calibration_settings.h"
#include "sensesp/system/hash.h"
#include "sensesp/system/saveable.h"
#include "sensesp/ui/config_item.h"

namespace BoatEngine {

class SpiffsCalibrationSlots : public SenderCalibrationSlots {
public:
    explicit SpiffsCalibrationSlots(const String& path) : path_(path) {}

    SenderCalibrationSlotRead read(int slot, std::string& content) override {
        const String filename = slotPath(slot);
        if (!SPIFFS.exists(filename)) {
            return SenderCalibrationSlotRead::Missing;
        }
        File file = SPIFFS.open(filename, "r");
        if (!file) {
            return SenderCalibrationSlotRead::Error;
        }
        const String value = file.readString();
        file.close();
        content.assign(value.c_str(), value.length());
        return SenderCalibrationSlotRead::Found;
    }

    bool write(int slot, const std::string& content) override {
        File file = SPIFFS.open(slotPath(slot), "w");
        if (!file) {
            return false;
        }
        const size_t written = file.write(
            reinterpret_cast<const uint8_t*>(content.data()), content.size());
        const bool failed = written != content.size() || file.getWriteError();
        file.close();
        return !failed;
    }

private:
    String slotPath(int slot) const {
        return String("/") + sensesp::Base64Sha1(path_) + "." + String(slot);
    }

    const String path_;
};

class SenderCalibrationConfig : public sensesp::Saveable,
                                public sensesp::Serializable {
public:
    SenderCalibrationConfig(const String& path, bool pressure)
        : Saveable(path), pressure_(pressure), slots_(path), journal_(slots_) {
        load();
    }

    bool refresh() override { return true; }

    bool save() override { return journal_.persisted(); }

    bool load() override {
        const auto result = journal_.load(calibration_);
        if (result == SenderCalibrationLoadResult::Recovered ||
            result == SenderCalibrationLoadResult::Error) {
            ESP_LOGE("SenderCalibration", "Invalid or unreadable slot for %s", config_path_.c_str());
        }
        return result == SenderCalibrationLoadResult::Loaded ||
               result == SenderCalibrationLoadResult::Recovered;
    }

    bool to_json(JsonObject& json) override {
        return senderCalibrationToForm(json, calibration_, pressure_);
    }

    bool from_json(const JsonObject& json) override {
        // SensESP's HTTP handler ignores save() failures, so commit before accepting.
        JsonDocument converted;
        JsonObject object = converted.to<JsonObject>();
        if (!json["samples"].is<JsonArrayConst>() &&
            (!senderCalibrationFormToJson(json, object, pressure_) || converted.overflowed())) {
            ESP_LOGE("SenderCalibration", "Invalid calibration form for %s", config_path_.c_str());
            return false;
        }
        const auto result = json["samples"].is<JsonArrayConst>()
            ? updateSenderCalibration(json, calibration_, journal_)
            : updateSenderCalibration(object, calibration_, journal_);
        if (result != SenderCalibrationUpdateResult::Applied) {
            ESP_LOGE("SenderCalibration", "%s calibration for %s",
                     result == SenderCalibrationUpdateResult::Invalid ? "Invalid" : "Cannot save",
                     config_path_.c_str());
            return false;
        }
        return true;
    }

    bool isPressure() const { return pressure_; }
    size_t pointCount() const { return calibration_.points().size(); }

private:
    const bool pressure_;
    SpiffsCalibrationSlots slots_;
    SenderCalibrationJournal journal_;
    SenderCalibration calibration_;
};

const String ConfigSchema(const SenderCalibrationConfig& config) {
    JsonDocument document;
    JsonObject schema = document.to<JsonObject>();
    if (!senderCalibrationFormSchema(schema, config.isPressure(), config.pointCount()) ||
        document.overflowed()) {
        ESP_LOGE("SenderCalibration", "Cannot create calibration schema");
        return "{}";
    }
    String result;
    serializeJson(document, result);
    return result;
}

void setupSenderCalibrationConfiguration() {
    const char* description =
        "Set the number of points to 0 to clear, or 2 or more and fill those points in "
        "increasing ADC voltage order. Unused fields are ignored. Use independent reference "
        "measurements. Readings and alarms are not enabled by these settings.";
    sensesp::ConfigItem(new SenderCalibrationConfig("/ads1115/oilPressure/calibration", true))
        ->set_title("Oil Pressure Sender Calibration")
        ->set_description(description)
        ->set_sort_order(280);
    sensesp::ConfigItem(new SenderCalibrationConfig("/ads1115/coolantTemperature/calibration", false))
        ->set_title("VP Coolant Sender Calibration")
        ->set_description(description)
        ->set_sort_order(290);
}

} // namespace BoatEngine
