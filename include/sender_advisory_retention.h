#pragma once

#include "sender_advisory_alarm.h"

namespace BoatEngine {

class SenderAdvisoryStore {
public:
    virtual ~SenderAdvisoryStore() = default;
    virtual bool write(bool active) = 0;
    virtual bool read(bool& active) = 0;
};

enum class SenderAdvisoryRetentionResult {
    Applied,
    InvalidConfig,
    AlreadyInitialized,
    StorageError
};

struct SenderAdvisoryUpdate {
    SenderAdvisoryStatus status;
    bool storage_error;
};

class SenderAdvisoryRetention {
public:
    SenderAdvisoryRetention(SenderAdvisoryKind kind, SenderAdvisoryStore& store)
        : alarm_(kind), store_(store) {}

    SenderAdvisoryRetentionResult configure(const SenderAdvisoryConfig& config);
    // Only an independently confirmed initialization may establish this state.
    // A stored value alone cannot establish continuity across a restart.
    SenderAdvisoryRetentionResult initialize(bool active);
    SenderAdvisoryUpdate update(SenderReadingStatus reading_status, float value,
                                EngineRunState engine, uint64_t now_ms);

private:
    bool persist(bool active);
    bool persistChange(bool previous);

    SenderAdvisoryAlarm alarm_;
    SenderAdvisoryStore& store_;
    bool initialized_ = false;
    bool storage_error_ = false;
};

} // namespace BoatEngine
