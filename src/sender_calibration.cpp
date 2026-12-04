#include "sender_calibration.h"

#include <cmath>

namespace BoatEngine {

bool SenderCalibration::setPoints(const std::vector<SenderCalibrationPoint>& points) {
    if (points.size() == 1 || points.size() > MAX_POINTS) {
        return false;
    }

    for (std::size_t i = 0; i < points.size(); ++i) {
        const auto& point = points[i];
        if (!std::isfinite(point.voltage) || !std::isfinite(point.value) ||
            point.voltage < 0 || point.value < 0 ||
            (i > 0 && point.voltage <= points[i - 1].voltage)) {
            return false;
        }
    }

    points_ = points;
    return true;
}

SenderCalibrationResult SenderCalibration::evaluate(float voltage, float& value) const {
    if (!std::isfinite(voltage) || voltage < 0) {
        return SenderCalibrationResult::InvalidInput;
    }
    if (points_.empty()) {
        return SenderCalibrationResult::Unconfigured;
    }
    if (voltage < points_.front().voltage || voltage > points_.back().voltage) {
        return SenderCalibrationResult::OutOfRange;
    }

    for (std::size_t i = 1; i < points_.size(); ++i) {
        if (voltage <= points_[i].voltage) {
            const auto& left = points_[i - 1];
            const auto& right = points_[i];
            const double fraction = (static_cast<double>(voltage) - left.voltage) /
                                    (static_cast<double>(right.voltage) - left.voltage);
            value = static_cast<float>(left.value + fraction *
                                       (static_cast<double>(right.value) - left.value));
            return SenderCalibrationResult::Valid;
        }
    }

    return SenderCalibrationResult::OutOfRange;
}

bool SenderRatioCalibration::setPoints(const std::vector<SenderRatioCalibrationPoint>& points) {
    if (points.size() > SenderCalibration::MAX_POINTS) {
        return false;
    }
    std::vector<SenderCalibrationPoint> ratios;
    ratios.reserve(points.size());
    for (const auto& point : points) {
        if (!std::isfinite(point.sender_voltage) || point.sender_voltage < 0 ||
            !std::isfinite(point.reference_voltage) || point.reference_voltage <= 0) {
            return false;
        }
        ratios.push_back({point.sender_voltage / point.reference_voltage, point.value});
    }
    SenderCalibration curve;
    if (!curve.setPoints(ratios)) {
        return false;
    }
    points_ = points;
    curve_ = curve;
    return true;
}

} // namespace BoatEngine
