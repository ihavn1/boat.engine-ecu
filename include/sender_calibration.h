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

} // namespace BoatEngine
