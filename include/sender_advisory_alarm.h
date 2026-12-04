#pragma once

#include <cstdint>
#include <limits>

#include "sender_reading.h"

namespace BoatEngine {

enum class SenderAdvisoryKind {
    LowOilPressure,
    HighCoolantTemperature
};

enum class EngineRunState {
    Unknown,
    Stopped,
    Running
};

enum class SenderAdvisoryStatus {
    Disabled,
    Unknown,
    Suppressed,
    Normal,
    Pending,
    Active
};

struct SenderAdvisoryConfig {
    bool enabled = false;
    float threshold = std::numeric_limits<float>::quiet_NaN();
    float hysteresis = std::numeric_limits<float>::quiet_NaN();
    uint32_t activation_delay_ms = 0;
    uint32_t recovery_delay_ms = 0;
    uint32_t max_observation_gap_ms = 0;
};

class SenderAdvisoryAlarm {
public:
    explicit SenderAdvisoryAlarm(SenderAdvisoryKind kind) : kind_(kind) {}

    bool configure(const SenderAdvisoryConfig& config);
    // Restore only from trustworthy persisted state or a confirmed first-time initialization.
    void restoreRetainedState(bool active);
    bool retainedState(bool& active) const;
    SenderAdvisoryStatus update(SenderReadingStatus reading_status, float value,
                                EngineRunState engine, uint64_t now_ms);

private:
    bool delayElapsed(uint64_t now_ms, uint32_t delay_ms);
    void resetTimer();
    void resetObservation();

    const SenderAdvisoryKind kind_;
    SenderAdvisoryConfig config_;
    bool retained_state_known_ = false;
    bool active_ = false;
    bool timer_running_ = false;
    uint64_t timer_started_ms_ = 0;
    bool observation_valid_ = false;
    uint64_t last_observation_ms_ = 0;
};

} // namespace BoatEngine
