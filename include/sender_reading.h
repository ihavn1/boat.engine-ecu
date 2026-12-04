#pragma once

#include "ads1115_diagnostics.h"
#include "sender_calibration.h"

namespace BoatEngine {

enum class SenderInputQuality {
    Unknown,
    Fault,
    // Must reflect current input health; a plausible ADC voltage is not proof.
    Validated
};

struct SenderReadingGate {
    bool enabled = false;
    bool interface_validated = false;
    bool calibration_validated = false;
    SenderInputQuality input_quality = SenderInputQuality::Unknown;
    uint32_t max_sample_age_ms = 0;
};

enum class SenderReadingStatus {
    Disabled,
    InterfaceUnverified,
    CalibrationUnverified,
    InputUnknown,
    InputFault,
    InvalidConfiguration,
    SampleUnavailable,
    SampleInvalid,
    SampleStale,
    CalibrationMissing,
    OutsideCalibration,
    Valid
};

SenderReadingStatus evaluateSenderReading(const SenderReadingGate& gate,
                                          const Ads1115Sample& sample,
                                          uint32_t now_ms,
                                          const SenderCalibration& calibration,
                                          float& value);

} // namespace BoatEngine
