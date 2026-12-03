#include "temperature_sensor_startup.h"

#include <cctype>
#include <cstring>

namespace BoatEngine {

TemperatureAddressState classifyTemperatureAddress(const char* address) {
    if (address == nullptr || std::strlen(address) != 23) {
        return TemperatureAddressState::Invalid;
    }

    bool nonzero = false;
    for (std::size_t i = 0; i < 23; ++i) {
        if (i % 3 == 2) {
            if (address[i] != ':') {
                return TemperatureAddressState::Invalid;
            }
        } else {
            if (!std::isxdigit(static_cast<unsigned char>(address[i]))) {
                return TemperatureAddressState::Invalid;
            }
            nonzero = nonzero || address[i] != '0';
        }
    }
    return nonzero ? TemperatureAddressState::Configured
                   : TemperatureAddressState::Unconfigured;
}

std::vector<std::size_t> temperatureSensorStartupOrder(
    const std::vector<TemperatureAddressState>& states) {
    std::vector<std::size_t> order;
    for (const auto desired : {TemperatureAddressState::Configured,
                               TemperatureAddressState::Unconfigured}) {
        for (std::size_t i = 0; i < states.size(); ++i) {
            if (states[i] == desired) {
                order.push_back(i);
            }
        }
    }
    return order;
}

} // namespace BoatEngine
