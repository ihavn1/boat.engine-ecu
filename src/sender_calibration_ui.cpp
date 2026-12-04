#include "sender_calibration_ui.h"

#include <ArduinoJson.h>
#include <SPIFFS.h>
#include <cerrno>
#include <sys/stat.h>

#include "sender_calibration_settings.h"
#include "sensesp/system/hash.h"
#include "sensesp/system/saveable.h"
#include "sensesp/ui/config_item.h"

namespace BoatEngine {

class SpiffsCalibrationSlots : public SenderCalibrationSlots {
public:
    explicit SpiffsCalibrationSlots(const String& path) : path_(path) {}

    SenderCalibrationSlotRead read(int slot, std::string& content) override {
        if (SPIFFS.totalBytes() == 0) {
            return SenderCalibrationSlotRead::Error;
        }
        const String filename = slotPath(slot);
        // SensESP mounts SPIFFS at its default VFS path.
        const String absolute = String("/spiffs") + filename;
        struct stat info;
        if (stat(absolute.c_str(), &info) != 0) {
            return errno == ENOENT ? SenderCalibrationSlotRead::Missing
                                   : SenderCalibrationSlotRead::Error;
        }
        if (!S_ISREG(info.st_mode)) {
            return SenderCalibrationSlotRead::Error;
        }
        File file = SPIFFS.open(filename, "r");
        if (!file) {
            return SenderCalibrationSlotRead::Error;
        }
        const size_t size = file.size();
        const String value = file.readString();
        file.close();
        if (value.length() != size) {
            return SenderCalibrationSlotRead::Error;
        }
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

    bool save() override { return !storage_error_ && journal_.persisted(); }

    bool load() override {
        const auto result = journal_.load(calibration_);
        storage_error_ = result == SenderCalibrationLoadResult::Error;
        if (storage_error_) {
            ESP_LOGE("SenderCalibration", "Invalid or unreadable slot for %s", config_path_.c_str());
        }
        return result == SenderCalibrationLoadResult::Loaded;
    }

    bool to_json(JsonObject& json) override {
        json["storageStatus"] = storage_error_ ? "Storage error; calibration unavailable"
            : journal_.persisted() ? "Saved" : "Not configured";
        return senderRatioCalibrationToForm(json, calibration_, pressure_);
    }

    bool from_json(const JsonObject& json) override {
        // SensESP's HTTP handler ignores save() failures, so commit before accepting.
        JsonDocument converted;
        JsonObject object = converted.to<JsonObject>();
        if (storage_error_) {
            ESP_LOGE("SenderCalibration", "Storage unavailable for %s", config_path_.c_str());
            return false;
        }
        if (!json["samples"].is<JsonArrayConst>() &&
            (!senderRatioCalibrationFormToJson(json, object, pressure_) || converted.overflowed())) {
            ESP_LOGE("SenderCalibration", "Invalid calibration form for %s", config_path_.c_str());
            return false;
        }
        const auto result = json["samples"].is<JsonArrayConst>()
            ? updateSenderRatioCalibration(json, calibration_, journal_)
            : updateSenderRatioCalibration(object, calibration_, journal_);
        if (result != SenderCalibrationUpdateResult::Applied) {
            storage_error_ = result == SenderCalibrationUpdateResult::StorageError;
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
    SenderRatioCalibrationJournal journal_;
    SenderRatioCalibration calibration_;
    bool storage_error_ = false;
};

const String ConfigSchema(const SenderCalibrationConfig& config) {
    JsonDocument document;
    JsonObject schema = document.to<JsonObject>();
    if (!senderRatioCalibrationFormSchema(schema, config.isPressure(), config.pointCount()) ||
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
        "Enter the displayed sender and A3 ADC voltages (up to 6 decimals) for each point and an independently "
        "measured value, in increasing sender/A3 ratio order. Set the number of points to 0 "
        "to clear or at least 2 to calibrate. Previous voltage-only curves remain stored "
        "but are not used; new ratio calibration is required. Readings and alarms stay disabled.";
    sensesp::ConfigItem(new SenderCalibrationConfig("/ads1115/oilPressure/ratioCalibration", true))
        ->set_title("Oil Pressure Sender Ratio Calibration")
        ->set_description(description)
        ->set_sort_order(280);
    sensesp::ConfigItem(new SenderCalibrationConfig("/ads1115/coolantTemperature/ratioCalibration", false))
        ->set_title("VP Coolant Sender Ratio Calibration")
        ->set_description(description)
        ->set_sort_order(290);
}

} // namespace BoatEngine
