#include "sender_advisory_retention.h"

namespace BoatEngine {

bool SenderAdvisoryRetention::persist(bool active) {
    bool stored = !active;
    if (!store_.write(kind_, active) || !store_.read(kind_, stored) || stored != active) {
        storage_error_ = true;
        return false;
    }
    return true;
}

bool SenderAdvisoryRetention::persistChange(bool previous) {
    bool active = false;
    if (!alarm_.retainedState(active)) {
        storage_error_ = true;
        return false;
    }
    return active == previous || persist(active);
}

SenderAdvisoryRetentionResult SenderAdvisoryRetention::configure(
    const SenderAdvisoryConfig& config) {
    if (storage_error_) {
        return SenderAdvisoryRetentionResult::StorageError;
    }
    bool previous = false;
    const bool known = alarm_.retainedState(previous);
    if (!alarm_.configure(config)) {
        return SenderAdvisoryRetentionResult::InvalidConfig;
    }
    if (known && !persistChange(previous)) {
        return SenderAdvisoryRetentionResult::StorageError;
    }
    return SenderAdvisoryRetentionResult::Applied;
}

SenderAdvisoryRetentionResult SenderAdvisoryRetention::initialize(bool active) {
    if (storage_error_) {
        return SenderAdvisoryRetentionResult::StorageError;
    }
    if (initialized_) {
        return SenderAdvisoryRetentionResult::AlreadyInitialized;
    }
    if (!persist(active)) {
        return SenderAdvisoryRetentionResult::StorageError;
    }
    alarm_.restoreRetainedState(active);
    initialized_ = true;
    return SenderAdvisoryRetentionResult::Applied;
}

SenderAdvisoryUpdate SenderAdvisoryRetention::update(
    SenderReadingStatus reading_status, float value, EngineRunState engine, uint64_t now_ms) {
    if (storage_error_) {
        return {SenderAdvisoryStatus::Unknown, true};
    }
    bool previous = false;
    const bool known = alarm_.retainedState(previous);
    const auto status = alarm_.update(reading_status, value, engine, now_ms);
    if (!known && status != SenderAdvisoryStatus::Disabled) {
        return {SenderAdvisoryStatus::Unknown, false};
    }
    if (known && !persistChange(previous)) {
        return {SenderAdvisoryStatus::Unknown, true};
    }
    return {status, false};
}

} // namespace BoatEngine
