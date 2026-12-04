#include "sender_reading.h"

namespace BoatEngine {

SenderReadingStatus evaluateSenderReading(const SenderReadingGate& gate,
                                          const Ads1115Sample& sample,
                                          uint32_t now_ms,
                                          const SenderCalibration& calibration,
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
    if (gate.max_sample_age_ms == 0) {
        return SenderReadingStatus::InvalidConfiguration;
    }
    if (sample.status == Ads1115SampleStatus::Unavailable) {
        return SenderReadingStatus::SampleUnavailable;
    }
    if (sample.status != Ads1115SampleStatus::Valid || sample.raw < 0 ||
        sample.raw == 0x7fff) {
        return SenderReadingStatus::SampleInvalid;
    }
    if (now_ms - sample.timestamp_ms >= gate.max_sample_age_ms) {
        return SenderReadingStatus::SampleStale;
    }

    float evaluated = 0;
    switch (calibration.evaluate(sample.raw * kAds1115VoltsPerCount, evaluated)) {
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
