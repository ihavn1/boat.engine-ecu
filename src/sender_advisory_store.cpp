#include "sender_advisory_store.h"

#include <algorithm>

namespace BoatEngine {
namespace {

constexpr size_t kRecordSize = 9;

bool makeRecord(SenderAdvisoryKind kind, bool active, uint8_t* record) {
    uint8_t channel;
    switch (kind) {
        case SenderAdvisoryKind::LowOilPressure:
            channel = 0;
            break;
        case SenderAdvisoryKind::HighCoolantTemperature:
            channel = 1;
            break;
        default:
            return false;
    }

    const uint8_t state = active ? 1 : 0;
    const uint8_t value[kRecordSize] = {
        'B', 'S', 'A', 'R', 1, channel, static_cast<uint8_t>(channel ^ 0xff),
        state, static_cast<uint8_t>(state ^ 0xff)
    };
    std::copy(value, value + kRecordSize, record);
    return true;
}

} // namespace

bool SenderAdvisoryRecordStore::write(SenderAdvisoryKind kind, bool active) {
    uint8_t record[kRecordSize];
    return makeRecord(kind, active, record) && io_.write(kind, record, sizeof(record));
}

bool SenderAdvisoryRecordStore::read(SenderAdvisoryKind kind, bool& active) {
    uint8_t record[kRecordSize];
    uint8_t expected[kRecordSize];
    if (!makeRecord(kind, false, expected) || !io_.read(kind, record, sizeof(record))) {
        return false;
    }
    if (std::equal(record, record + kRecordSize, expected)) {
        active = false;
        return true;
    }
    makeRecord(kind, true, expected);
    if (std::equal(record, record + kRecordSize, expected)) {
        active = true;
        return true;
    }
    return false;
}

} // namespace BoatEngine
