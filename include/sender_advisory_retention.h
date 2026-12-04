#pragma once

#include "sender_advisory_alarm.h"

namespace BoatEngine {

class SenderAdvisoryStore {
public:
    virtual ~SenderAdvisoryStore() = default;
    virtual bool write(SenderAdvisoryKind kind, bool active) = 0;
    virtual bool read(SenderAdvisoryKind kind, bool& active) = 0;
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
        : kind_(kind), alarm_(kind), store_(store) {}

    SenderAdvisoryRetentionResult configure(const SenderAdvisoryConfig& config);
    // Only an independently confirmed initialization may establish this state.
    // A stored value alone cannot establish continuity across a restart.
    SenderAdvisoryRetentionResult initialize(bool active);
    SenderAdvisoryUpdate update(SenderReadingStatus reading_status, float value,
                                EngineRunState engine, uint64_t now_ms);

private:
    bool persist(bool active);
    bool persistChange(bool previous);

    const SenderAdvisoryKind kind_;
    SenderAdvisoryAlarm alarm_;
    SenderAdvisoryStore& store_;
    bool initialized_ = false;
    bool storage_error_ = false;
};

} // namespace BoatEngine
