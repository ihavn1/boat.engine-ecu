#include "sender_advisory_alarm.h"

#include <cmath>

namespace BoatEngine {

bool SenderAdvisoryAlarm::configure(const SenderAdvisoryConfig& config) {
    if (config.enabled &&
        (!std::isfinite(config.threshold) || config.threshold < 0 ||
         !std::isfinite(config.hysteresis) || config.hysteresis < 0 ||
         config.max_observation_gap_ms == 0 ||
         (kind_ == SenderAdvisoryKind::HighCoolantTemperature &&
          config.hysteresis > config.threshold) ||
         (kind_ == SenderAdvisoryKind::LowOilPressure &&
          !std::isfinite(config.threshold + config.hysteresis)))) {
        return false;
    }

    if (config_.enabled != config.enabled ||
        config_.threshold != config.threshold ||
        config_.hysteresis != config.hysteresis ||
        config_.activation_delay_ms != config.activation_delay_ms ||
        config_.recovery_delay_ms != config.recovery_delay_ms ||
        config_.max_observation_gap_ms != config.max_observation_gap_ms) {
        resetObservation();
    }
    config_ = config;
    if (!config.enabled && retained_state_known_) {
        active_ = false;
    }
    return true;
}

void SenderAdvisoryAlarm::restoreRetainedState(bool active) {
    active_ = active;
    retained_state_known_ = true;
    resetObservation();
}

bool SenderAdvisoryAlarm::retainedState(bool& active) const {
    if (!retained_state_known_) {
        return false;
    }
    active = active_;
    return true;
}

bool SenderAdvisoryAlarm::delayElapsed(uint64_t now_ms, uint32_t delay_ms) {
    if (!timer_running_ || now_ms < timer_started_ms_) {
        timer_started_ms_ = now_ms;
        timer_running_ = true;
    }
    return now_ms - timer_started_ms_ >= delay_ms;
}

void SenderAdvisoryAlarm::resetTimer() {
    timer_running_ = false;
}

void SenderAdvisoryAlarm::resetObservation() {
    resetTimer();
    observation_valid_ = false;
}

SenderAdvisoryStatus SenderAdvisoryAlarm::update(SenderReadingStatus reading_status,
                                                  float value, EngineRunState engine,
                                                  uint64_t now_ms) {
    if (!config_.enabled) {
        resetObservation();
        return SenderAdvisoryStatus::Disabled;
    }
    if (kind_ == SenderAdvisoryKind::LowOilPressure) {
        if (engine == EngineRunState::Stopped) {
            resetObservation();
            return SenderAdvisoryStatus::Suppressed;
        }
        if (engine != EngineRunState::Running) {
            resetObservation();
            return SenderAdvisoryStatus::Unknown;
        }
    }
    if (!retained_state_known_) {
        resetObservation();
        return SenderAdvisoryStatus::Unknown;
    }
    if (reading_status != SenderReadingStatus::Valid ||
        !std::isfinite(value) || value < 0) {
        resetObservation();
        return SenderAdvisoryStatus::Unknown;
    }

    if (observation_valid_ &&
        (now_ms < last_observation_ms_ ||
         now_ms - last_observation_ms_ > config_.max_observation_gap_ms)) {
        resetTimer();
    }
    observation_valid_ = true;
    last_observation_ms_ = now_ms;

    const bool low = kind_ == SenderAdvisoryKind::LowOilPressure;
    if (active_) {
        const bool recovered = low ? value >= config_.threshold + config_.hysteresis
                                   : value <= config_.threshold - config_.hysteresis;
        if (!recovered) {
            resetTimer();
            return SenderAdvisoryStatus::Active;
        }
        if (!delayElapsed(now_ms, config_.recovery_delay_ms)) {
            return SenderAdvisoryStatus::Active;
        }
        active_ = false;
        resetTimer();
        return SenderAdvisoryStatus::Normal;
    }

    const bool breached = low ? value < config_.threshold : value > config_.threshold;
    if (!breached) {
        resetTimer();
        return SenderAdvisoryStatus::Normal;
    }
    if (!delayElapsed(now_ms, config_.activation_delay_ms)) {
        return SenderAdvisoryStatus::Pending;
    }
    active_ = true;
    resetTimer();
    return SenderAdvisoryStatus::Active;
}

} // namespace BoatEngine
