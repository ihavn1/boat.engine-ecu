#pragma once

#include <limits>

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
    SenderInputQuality reference_quality = SenderInputQuality::Unknown;
    bool reference_limits_validated = false;
    float reference_min_voltage = std::numeric_limits<float>::quiet_NaN();
    float reference_max_voltage = std::numeric_limits<float>::quiet_NaN();
    bool sample_timing_validated = false;
    uint32_t max_sample_age_ms = 0;
    uint32_t max_pair_skew_ms = 0;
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
    ReferenceUnknown,
    ReferenceFault,
    ReferenceUnavailable,
    ReferenceInvalid,
    ReferenceStale,
    ReferenceOutOfRange,
    SamplesTooFarApart,
    CalibrationMissing,
    OutsideCalibration,
    Valid
};

SenderReadingStatus evaluateSenderReading(const SenderReadingGate& gate,
                                          const Ads1115Sample& sample,
                                          const Ads1115Sample& reference,
                                          uint32_t now_ms,
                                          const SenderRatioCalibration& calibration,
                                          float& value);

} // namespace BoatEngine
