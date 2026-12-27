#pragma once

#include <cstdint>
#include "ecu_shutdown_interfaces.h"

namespace BoatEngine {

using IClock = ecu_common::IClock;

class IEngineHoursStore {
public:
    virtual ~IEngineHoursStore() = default;
    virtual bool save(uint64_t milliseconds) = 0;
};

using ISleepController = ecu_common::ISleepController;

// Guards EngineHoursCounter state against concurrent access from the RPM
// update path and the shutdown ISR task, which can run on different cores.
class ICriticalSection {
public:
    virtual ~ICriticalSection() = default;
    virtual void enter() = 0;
    virtual void exit() = 0;
};

// Default no-op lock used by native/desktop tests, which are single-threaded.
class NullCriticalSection : public ICriticalSection {
public:
    void enter() override {}
    void exit() override {}

    static NullCriticalSection& instance() {
        static NullCriticalSection null_section;
        return null_section;
    }
};

} // namespace BoatEngine