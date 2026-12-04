#include "ads1115_diagnostics.h"

namespace BoatEngine {

namespace {
constexpr uint16_t kConfigBase = 0x8383; // Single shot, +/-4.096 V, 128 SPS, comparator off.
constexpr unsigned int kChannels[] = {0, 1, 3};
constexpr uint16_t kMux[] = {0x4000, 0x5000, 0x7000};
constexpr unsigned int kChannelCount = sizeof(kChannels) / sizeof(kChannels[0]);
constexpr uint32_t kConversionTimeoutMs = 250;
constexpr uint32_t kRetryDelayMs = 1000;
constexpr uint32_t kStaleMs = 2000;
}

void Ads1115Diagnostics::configure(bool enabled, uint8_t address) {
    if (enabled == enabled_ && address == address_) {
        return;
    }
    enabled_ = enabled;
    address_ = address;
    bus_started_ = false;
    pending_ = false;
    retry_wait_ = false;
    channel_ = 0;
    for (auto& sample : samples_) {
        sample = Ads1115Sample();
    }
    status_ = enabled ? Ads1115Status::Starting : Ads1115Status::Disabled;
}

void Ads1115Diagnostics::fail(Ads1115Status status, uint32_t now_ms) {
    for (auto& sample : samples_) {
        sample.status = Ads1115SampleStatus::Unavailable;
    }
    status_ = status;
    pending_ = false;
    retry_wait_ = true;
    retry_ms_ = now_ms;
}

void Ads1115Diagnostics::tick(uint32_t now_ms) {
    if (!enabled_) {
        return;
    }
    if (retry_wait_) {
        if (now_ms - retry_ms_ < kRetryDelayMs) {
            return;
        }
        retry_wait_ = false;
    }
    if (!bus_started_) {
        if (!bus_.begin()) {
            fail(Ads1115Status::BusError, now_ms);
            return;
        }
        bus_started_ = true;
    }
    const uint16_t config = kConfigBase | kMux[channel_];
    if (!pending_) {
        if (!bus_.writeRegister(address_, 0x01, config)) {
            fail(Ads1115Status::BusError, now_ms);
            return;
        }
        pending_ = true;
        started_ms_ = now_ms;
        return;
    }
    uint16_t actual_config = 0;
    if (!bus_.readRegister(address_, 0x01, actual_config)) {
        fail(Ads1115Status::BusError, now_ms);
        return;
    }
    if ((actual_config & 0x7fff) != (config & 0x7fff)) {
        fail(Ads1115Status::UnexpectedConfig, now_ms);
        return;
    }
    if ((actual_config & 0x8000) == 0) {
        if (now_ms - started_ms_ >= kConversionTimeoutMs) {
            fail(Ads1115Status::ConversionTimeout, now_ms);
        }
        return;
    }
    uint16_t raw = 0;
    if (!bus_.readRegister(address_, 0x00, raw)) {
        fail(Ads1115Status::BusError, now_ms);
        return;
    }
    Ads1115Sample& sample = samples_[kChannels[channel_]];
    sample.raw = raw < 0x7fff ? static_cast<int16_t>(raw) : 0;
    sample.timestamp_ms = now_ms;
    sample.status = raw >= 0x7fff ? Ads1115SampleStatus::Invalid
                                  : Ads1115SampleStatus::Valid;
    status_ = Ads1115Status::Sampling;
    channel_ = (channel_ + 1) % kChannelCount;
    pending_ = false;
}

Ads1115Sample Ads1115Diagnostics::sample(unsigned int channel, uint32_t now_ms) const {
    if (channel >= 4 || channel == 2) {
        return Ads1115Sample();
    }
    Ads1115Sample result = samples_[channel];
    if (result.status != Ads1115SampleStatus::Unavailable &&
        now_ms - result.timestamp_ms >= kStaleMs) {
        result.status = Ads1115SampleStatus::Unavailable;
    }
    return result;
}

} // namespace BoatEngine
