#include "sender_reading.h"

#include <cmath>
#include <limits>

namespace BoatEngine {

SenderReadingStatus evaluateSenderReading(const SenderReadingGate& gate,
                                          const Ads1115Sample& sample,
                                          const Ads1115Sample& reference,
                                          uint32_t now_ms,
                                          const SenderRatioCalibration& calibration,
                                          float& value) {
    if (!gate.enabled) {
        return SenderReadingStatus::Disabled;
    }
    if (!gate.interface_validated) {
        return SenderReadingStatus::InterfaceUnverified;
    }
    if (!gate.calibration_validated) {
        return SenderReadingStatus::CalibrationUnverified;
    }
    if (gate.input_quality == SenderInputQuality::Unknown) {
        return SenderReadingStatus::InputUnknown;
    }
    if (gate.input_quality != SenderInputQuality::Validated) {
        return SenderReadingStatus::InputFault;
    }
    if (gate.reference_quality == SenderInputQuality::Unknown) {
        return SenderReadingStatus::ReferenceUnknown;
    }
    if (gate.reference_quality != SenderInputQuality::Validated) {
        return SenderReadingStatus::ReferenceFault;
    }
    if (!gate.reference_limits_validated || !gate.sample_timing_validated ||
        !std::isfinite(gate.reference_min_voltage) ||
        !std::isfinite(gate.reference_max_voltage) || gate.reference_min_voltage <= 0 ||
        gate.reference_max_voltage < gate.reference_min_voltage ||
        gate.max_sample_age_ms == 0 ||
        gate.max_sample_age_ms > static_cast<uint32_t>(std::numeric_limits<int32_t>::max()) ||
        gate.max_pair_skew_ms == 0 ||
        gate.max_pair_skew_ms > static_cast<uint32_t>(std::numeric_limits<int32_t>::max())) {
        return SenderReadingStatus::InvalidConfiguration;
    }
    if (sample.status == Ads1115SampleStatus::Unavailable) {
        return SenderReadingStatus::SampleUnavailable;
    }
    if (sample.status != Ads1115SampleStatus::Valid || sample.raw < 0 ||
        sample.raw == 0x7fff) {
        return SenderReadingStatus::SampleInvalid;
    }
    const uint32_t sample_age = now_ms - sample.timestamp_ms;
    if (sample_age >= gate.max_sample_age_ms) {
        return SenderReadingStatus::SampleStale;
    }

    if (reference.status == Ads1115SampleStatus::Unavailable) {
        return SenderReadingStatus::ReferenceUnavailable;
    }
    if (reference.status != Ads1115SampleStatus::Valid || reference.raw <= 0 ||
        reference.raw == 0x7fff) {
        return SenderReadingStatus::ReferenceInvalid;
    }
    const uint32_t reference_age = now_ms - reference.timestamp_ms;
    if (reference_age >= gate.max_sample_age_ms) {
        return SenderReadingStatus::ReferenceStale;
    }
    const uint32_t skew = sample_age > reference_age ? sample_age - reference_age
                                                       : reference_age - sample_age;
    if (skew > gate.max_pair_skew_ms) {
        return SenderReadingStatus::SamplesTooFarApart;
    }
    const double reference_voltage = reference.raw * kAds1115VoltsPerCount;
    if (reference_voltage < gate.reference_min_voltage ||
        reference_voltage > gate.reference_max_voltage) {
        return SenderReadingStatus::ReferenceOutOfRange;
    }
    const float ratio = static_cast<float>(sample.raw) / reference.raw;
    if (!std::isfinite(ratio)) {
        return SenderReadingStatus::SampleInvalid;
    }
    float evaluated = 0;
    switch (calibration.evaluate(ratio, evaluated)) {
        case SenderCalibrationResult::Valid:
            value = evaluated;
            return SenderReadingStatus::Valid;
        case SenderCalibrationResult::Unconfigured:
            return SenderReadingStatus::CalibrationMissing;
        case SenderCalibrationResult::OutOfRange:
            return SenderReadingStatus::OutsideCalibration;
        case SenderCalibrationResult::InvalidInput:
            return SenderReadingStatus::SampleInvalid;
    }
    return SenderReadingStatus::SampleInvalid;
}

} // namespace BoatEngine
