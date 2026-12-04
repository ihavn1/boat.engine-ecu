#pragma once

#include <cstddef>
#include <cstdint>

#include "sender_advisory_retention.h"

namespace BoatEngine {

class SenderAdvisoryRecordIO {
public:
    virtual ~SenderAdvisoryRecordIO() = default;
    virtual bool write(SenderAdvisoryKind kind, const uint8_t* data, size_t size) = 0;
    virtual bool read(SenderAdvisoryKind kind, uint8_t* data, size_t size) = 0;
};

class SenderAdvisoryRecordStore : public SenderAdvisoryStore {
public:
    explicit SenderAdvisoryRecordStore(SenderAdvisoryRecordIO& io) : io_(io) {}

    bool write(SenderAdvisoryKind kind, bool active) override;
    bool read(SenderAdvisoryKind kind, bool& active) override;

private:
    SenderAdvisoryRecordIO& io_;
};

} // namespace BoatEngine
