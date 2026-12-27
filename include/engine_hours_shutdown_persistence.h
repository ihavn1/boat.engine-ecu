#pragma once

#include "engine_hours_counter.h"
#include "engine_hours_interfaces.h"

namespace BoatEngine {

class EngineHoursShutdownPersistence
    : public ecu_common::IShutdownPersistence {
public:
    EngineHoursShutdownPersistence(EngineHoursCounter& counter,
                                   IEngineHoursStore& store)
        : counter_(counter), store_(store) {}

    bool save() override {
        return store_.save(counter_.elapsedMilliseconds());
    }

private:
    EngineHoursCounter& counter_;
    IEngineHoursStore& store_;
};

}  // namespace BoatEngine
