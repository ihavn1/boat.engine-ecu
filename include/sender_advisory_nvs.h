#pragma once

#include "sender_advisory_store.h"

namespace BoatEngine {

class SenderAdvisoryNvs : public SenderAdvisoryRecordIO {
public:
    bool write(SenderAdvisoryKind kind, const uint8_t* data, size_t size) override;
    bool read(SenderAdvisoryKind kind, uint8_t* data, size_t size) override;
};

} // namespace BoatEngine
