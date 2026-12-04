#pragma once

#include <cstdint>

namespace BoatEngine {

constexpr double kAds1115VoltsPerCount = 0.000125;

class Ads1115Bus {
public:
    virtual ~Ads1115Bus() = default;
    virtual bool begin() = 0;
    virtual bool writeRegister(uint8_t address, uint8_t reg, uint16_t value) = 0;
    virtual bool readRegister(uint8_t address, uint8_t reg, uint16_t& value) = 0;
};

enum class Ads1115Status {
    Disabled,
    Starting,
    Sampling,
    BusError,
    ConversionTimeout,
    UnexpectedConfig
};

enum class Ads1115SampleStatus {
    Unavailable,
    Valid,
    Invalid
};

struct Ads1115Sample {
    Ads1115SampleStatus status = Ads1115SampleStatus::Unavailable;
    int16_t raw = 0;
    uint32_t timestamp_ms = 0;
};

class Ads1115Diagnostics {
public:
    explicit Ads1115Diagnostics(Ads1115Bus& bus) : bus_(bus) {}

    void configure(bool enabled, uint8_t address);
    void tick(uint32_t now_ms);
    Ads1115Status status() const { return status_; }
    Ads1115Sample sample(unsigned int channel, uint32_t now_ms) const;

private:
    void fail(Ads1115Status status, uint32_t now_ms);

    Ads1115Bus& bus_;
    bool enabled_ = false;
    bool bus_started_ = false;
    bool pending_ = false;
    bool retry_wait_ = false;
    uint8_t address_ = 0x48;
    unsigned int channel_ = 0;
    uint32_t started_ms_ = 0;
    uint32_t retry_ms_ = 0;
    Ads1115Status status_ = Ads1115Status::Disabled;
    Ads1115Sample samples_[4];
};

} // namespace BoatEngine
