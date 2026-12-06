#include "ads1115_diagnostics_ui.h"

#include <Arduino.h>
#include <Wire.h>

#include "ads1115_diagnostics.h"
#include "sensesp.h"
#include "sensesp/system/saveable.h"
#include "sensesp/ui/config_item.h"
#include "sensesp/ui/status_page_item.h"

namespace BoatEngine {

namespace {
constexpr int kSdaPin = 21;
constexpr int kSclPin = 22;
constexpr uint32_t kPollMs = 100;
constexpr uint32_t kStatusStaleMs = 2000;

class WireAds1115Bus : public Ads1115Bus {
public:
    bool begin() override {
        Wire.setTimeOut(10);
        return Wire.begin(kSdaPin, kSclPin, 100000);
    }

    bool writeRegister(uint8_t address, uint8_t reg, uint16_t value) override {
        Wire.beginTransmission(address);
        size_t count = Wire.write(reg);
        count += Wire.write(static_cast<uint8_t>(value >> 8));
        count += Wire.write(static_cast<uint8_t>(value));
        const uint8_t result = Wire.endTransmission();
        return count == 3 && result == 0;
    }

    bool readRegister(uint8_t address, uint8_t reg, uint16_t& value) override {
        Wire.beginTransmission(address);
        const size_t count = Wire.write(reg);
        const uint8_t result = Wire.endTransmission(false);
        if (count != 1 || result != 0 ||
            Wire.requestFrom(address, static_cast<uint8_t>(2), static_cast<uint8_t>(true)) != 2) {
            return false;
        }
        const int high = Wire.read();
        const int low = Wire.read();
        if (high < 0 || low < 0) {
            return false;
        }
        value = static_cast<uint16_t>((high << 8) | low);
        return true;
    }
};

struct DiagnosticsSnapshot {
    Ads1115Status status = Ads1115Status::Disabled;
    Ads1115Sample samples[4];
    uint32_t timestamp_ms = 0;
};

class Ads1115Config;

class DiagnosticsStatusItem : public sensesp::StatusPageItemBase {
public:
    DiagnosticsStatusItem(Ads1115Config& owner, const String& name, int order, int channel);
    JsonDocument as_json() override;

private:
    Ads1115Config& owner_;
    const int channel_;
};

class Ads1115Config : public sensesp::Saveable, public sensesp::Serializable {
public:
    Ads1115Config()
        : Saveable("/ads1115/diagnostics"), diagnostics_(bus_),
          status_(*this, "ADS1115 communication", 10, -1),
          a0_(*this, "ADS1115 A0 temperature sender voltage (diagnostic)", 20, 0),
          a1_(*this, "ADS1115 A1 oil pressure sender voltage (diagnostic)", 30, 1),
          a2_(*this, "ADS1115 A2 conditioned 12 V ignition voltage (diagnostic)", 40, 2) {
        sensesp::event_loop()->onRepeat(kPollMs, [this]() { poll(); });
    }

    bool load() override { return false; }
    bool save() override { return true; }
    bool refresh() override { return true; }

    bool to_json(JsonObject& json) override {
        portENTER_CRITICAL(&lock_);
        const bool enabled = enabled_;
        const uint8_t address = address_;
        portEXIT_CRITICAL(&lock_);
        json["enabled"] = enabled;
        json["address"] = address;
        return true;
    }

    bool from_json(const JsonObject& json) override {
        if (!json["enabled"].is<bool>() || !json["address"].is<unsigned int>()) {
            ESP_LOGE("ADS1115", "Invalid diagnostic settings");
            return false;
        }
        const unsigned int address = json["address"].as<unsigned int>();
        if (address < 0x48 || address > 0x4b) {
            ESP_LOGE("ADS1115", "Invalid I2C address");
            return false;
        }
        const bool enabled = json["enabled"].as<bool>();
        portENTER_CRITICAL(&lock_);
        enabled_ = enabled;
        address_ = static_cast<uint8_t>(address);
        portEXIT_CRITICAL(&lock_);
        return true;
    }

    DiagnosticsSnapshot snapshot() {
        portENTER_CRITICAL(&lock_);
        const DiagnosticsSnapshot copy = snapshot_;
        portEXIT_CRITICAL(&lock_);
        return copy;
    }

private:
    void poll() {
        portENTER_CRITICAL(&lock_);
        const bool enabled = enabled_;
        const uint8_t address = address_;
        portEXIT_CRITICAL(&lock_);

        const uint32_t now = millis();
        diagnostics_.configure(enabled, address);
        diagnostics_.tick(now);
        DiagnosticsSnapshot next;
        next.status = diagnostics_.status();
        next.samples[0] = diagnostics_.sample(0, now);
        next.samples[1] = diagnostics_.sample(1, now);
        next.samples[3] = diagnostics_.sample(3, now);
        next.timestamp_ms = now;
        if (next.status != last_status_) {
            ESP_LOGI("ADS1115", "Diagnostic state changed: %d", static_cast<int>(next.status));
            last_status_ = next.status;
        }
        portENTER_CRITICAL(&lock_);
        snapshot_ = next;
        portEXIT_CRITICAL(&lock_);
    }

    portMUX_TYPE lock_ = portMUX_INITIALIZER_UNLOCKED;
    bool enabled_ = false;
    uint8_t address_ = 0x48;
    DiagnosticsSnapshot snapshot_;
    Ads1115Status last_status_ = Ads1115Status::Disabled;
    WireAds1115Bus bus_;
    Ads1115Diagnostics diagnostics_;
    DiagnosticsStatusItem status_;
    DiagnosticsStatusItem a0_;
    DiagnosticsStatusItem a1_;
    DiagnosticsStatusItem a2_;
};

DiagnosticsStatusItem::DiagnosticsStatusItem(
    Ads1115Config& owner, const String& name, int order, int channel)
    : StatusPageItemBase(name, "ADS1115 diagnostics", order), owner_(owner), channel_(channel) {
    if (status_page_items_.count(name) == 0) {
        status_page_items_[name] = this;
    } else {
        ESP_LOGE("ADS1115", "Duplicate diagnostic status item");
    }
}

JsonDocument DiagnosticsStatusItem::as_json() {
    const DiagnosticsSnapshot snapshot = owner_.snapshot();
    const bool stale = millis() - snapshot.timestamp_ms >= kStatusStaleMs;
    String value;
    if (stale) {
        value = "Unavailable (stale)";
    } else if (channel_ >= 0) {
        const Ads1115Sample& sample = snapshot.samples[channel_];
        if (sample.status == Ads1115SampleStatus::Valid &&
            millis() - sample.timestamp_ms < kStatusStaleMs) {
            value = String(sample.raw * kAds1115VoltsPerCount, 6) + " V";
        } else if (sample.status == Ads1115SampleStatus::Invalid) {
            value = "Invalid (negative or saturated)";
        } else {
            value = "Unavailable";
        }
    } else {
        switch (snapshot.status) {
            case Ads1115Status::Disabled: value = "Disabled"; break;
            case Ads1115Status::Starting: value = "Starting"; break;
            case Ads1115Status::Sampling: value = "Communicating"; break;
            case Ads1115Status::BusError: value = "I2C error or device absent"; break;
            case Ads1115Status::ConversionTimeout: value = "Conversion timeout"; break;
            case Ads1115Status::UnexpectedConfig: value = "Unexpected device configuration"; break;
        }
    }
    JsonDocument json;
    json["name"] = name_;
    json["value"] = value;
    json["group"] = group_;
    json["order"] = order_;
    return json;
}
const String ConfigSchema(const Ads1115Config&) {
    return R"schema({"type":"object","properties":{"enabled":{"type":"boolean","title":"Enable diagnostics until restart"},"address":{"type":"integer","title":"I2C address (decimal 72-75)","minimum":72,"maximum":75}}})schema";
}
}

void setupAds1115Diagnostics() {
    sensesp::ConfigItem(new Ads1115Config())
        ->set_title("ADS1115 Bench Diagnostics")
        ->set_description(
            "Off after every restart. Verify the ADDR pin and use its decimal address "
            "(72-75). A0, A1 and A2 show raw conditioned ADC voltages only; "
            "floating inputs are meaningless. Never connect 12 V wires directly. "
            "The ADC and I2C pull-ups must use 3.3 V.")
        ->set_sort_order(270);
}

} // namespace BoatEngine
