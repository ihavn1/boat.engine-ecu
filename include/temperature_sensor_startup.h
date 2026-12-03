#pragma once

#include <cstddef>
#include <vector>

namespace BoatEngine {

enum class TemperatureAddressState {
    Unconfigured,
    Configured,
    Invalid
};

TemperatureAddressState classifyTemperatureAddress(const char* address);

std::vector<std::size_t> temperatureSensorStartupOrder(
    const std::vector<TemperatureAddressState>& states);

} // namespace BoatEngine
