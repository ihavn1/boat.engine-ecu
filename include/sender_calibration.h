#pragma once

#include <vector>

namespace BoatEngine {

struct SenderCalibrationPoint {
    float voltage;
    float value;
};

enum class SenderCalibrationResult {
    Valid,
    Unconfigured,
    InvalidInput,
    OutOfRange
};

class SenderCalibration {
public:
    static constexpr unsigned int MAX_POINTS = 32;

    bool setPoints(const std::vector<SenderCalibrationPoint>& points);
    SenderCalibrationResult evaluate(float voltage, float& value) const;
    const std::vector<SenderCalibrationPoint>& points() const { return points_; }

private:
    std::vector<SenderCalibrationPoint> points_;
};

struct SenderRatioCalibrationPoint {
    float sender_voltage;
    float reference_voltage;
    float value;
};

class SenderRatioCalibration {
public:
    bool setPoints(const std::vector<SenderRatioCalibrationPoint>& points);
    SenderCalibrationResult evaluate(float ratio, float& value) const {
        return curve_.evaluate(ratio, value);
    }
    const std::vector<SenderRatioCalibrationPoint>& points() const { return points_; }

private:
    std::vector<SenderRatioCalibrationPoint> points_;
    SenderCalibration curve_;
};

} // namespace BoatEngine
