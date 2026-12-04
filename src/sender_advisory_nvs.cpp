#include "sender_advisory_nvs.h"

#include <Preferences.h>

namespace BoatEngine {
namespace {

constexpr const char* kNamespace = "sender-alarm";

const char* keyFor(SenderAdvisoryKind kind) {
    switch (kind) {
        case SenderAdvisoryKind::LowOilPressure:
            return "oil";
        case SenderAdvisoryKind::HighCoolantTemperature:
            return "temperature";
        default:
            return nullptr;
    }
}

} // namespace

bool SenderAdvisoryNvs::write(SenderAdvisoryKind kind, const uint8_t* data, size_t size) {
    const char* key = keyFor(kind);
    if (!key || !data || size == 0) {
        return false;
    }
    Preferences preferences;
    if (!preferences.begin(kNamespace, false)) {
        return false;
    }
    const size_t written = preferences.putBytes(key, data, size);
    preferences.end();
    return written == size;
}

bool SenderAdvisoryNvs::read(SenderAdvisoryKind kind, uint8_t* data, size_t size) {
    const char* key = keyFor(kind);
    if (!key || !data || size == 0) {
        return false;
    }
    Preferences preferences;
    if (!preferences.begin(kNamespace, true)) {
        return false;
    }
    const bool success = preferences.getBytesLength(key) == size &&
                         preferences.getBytes(key, data, size) == size;
    preferences.end();
    return success;
}

} // namespace BoatEngine
