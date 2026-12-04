#pragma once

#include <cstdint>
#include <string>

#include <ArduinoJson.h>

#include "sender_calibration.h"

namespace BoatEngine {

class SenderCalibrationStore {
public:
    virtual ~SenderCalibrationStore() = default;
    virtual bool store(const SenderCalibration& calibration) = 0;
};

enum class SenderCalibrationSlotRead {
    Found,
    Missing,
    Error
};

class SenderCalibrationSlots {
public:
    virtual ~SenderCalibrationSlots() = default;
    virtual SenderCalibrationSlotRead read(int slot, std::string& content) = 0;
    virtual bool write(int slot, const std::string& content) = 0;
};

enum class SenderCalibrationLoadResult {
    Loaded,
    Recovered,
    Empty,
    Error
};

class SenderCalibrationJournal : public SenderCalibrationStore {
public:
    explicit SenderCalibrationJournal(SenderCalibrationSlots& slots) : slots_(slots) {}

    SenderCalibrationLoadResult load(SenderCalibration& calibration);
    bool store(const SenderCalibration& calibration) override;
    bool persisted() const { return active_slot_ >= 0; }

private:
    SenderCalibrationSlots& slots_;
    int active_slot_ = -1;
    uint64_t generation_ = 0;
};

class SenderRatioCalibrationJournal {
public:
    explicit SenderRatioCalibrationJournal(SenderCalibrationSlots& slots) : slots_(slots) {}

    SenderCalibrationLoadResult load(SenderRatioCalibration& calibration);
    bool store(const SenderRatioCalibration& calibration);
    bool persisted() const { return active_slot_ >= 0; }

private:
    SenderCalibrationSlots& slots_;
    int active_slot_ = -1;
    uint64_t generation_ = 0;
    bool ready_ = false;
};

enum class SenderCalibrationUpdateResult {
    Applied,
    Invalid,
    StorageError
};

bool senderCalibrationFromJson(const JsonObjectConst& json, SenderCalibration& calibration);
bool senderCalibrationToJson(JsonObject& json, const SenderCalibration& calibration);
bool senderCalibrationFormToJson(const JsonObjectConst& form, JsonObject& json, bool pressure);
bool senderCalibrationToForm(JsonObject& form, const SenderCalibration& calibration, bool pressure);
bool senderCalibrationFormSchema(JsonObject& schema, bool pressure, size_t point_count);
bool senderRatioCalibrationFromJson(const JsonObjectConst& json, SenderRatioCalibration& calibration);
bool senderRatioCalibrationToJson(JsonObject& json, const SenderRatioCalibration& calibration);
bool senderRatioCalibrationFormToJson(const JsonObjectConst& form, JsonObject& json, bool pressure);
bool senderRatioCalibrationToForm(JsonObject& form, const SenderRatioCalibration& calibration, bool pressure);
bool senderRatioCalibrationFormSchema(JsonObject& schema, bool pressure, size_t point_count);
SenderCalibrationUpdateResult updateSenderCalibration(
    const JsonObjectConst& json, SenderCalibration& calibration, SenderCalibrationStore& store);
SenderCalibrationUpdateResult updateSenderRatioCalibration(
    const JsonObjectConst& json, SenderRatioCalibration& calibration, SenderRatioCalibrationJournal& store);

} // namespace BoatEngine
