#include <cmath>
#include <limits>
#include <vector>

#ifdef ARDUINO
#include <Arduino.h>
#endif

#include <unity.h>

#include "sender_calibration.h"

using namespace BoatEngine;

void setUp() {}
void tearDown() {}

void test_interpolates_increasing_and_decreasing_curves() {
    SenderCalibration pressure;
    SenderCalibration temperature;
    TEST_ASSERT_TRUE(pressure.setPoints({{0.5f, 0.0f}, {1.5f, 200000.0f}, {3.0f, 800000.0f}}));
    TEST_ASSERT_TRUE(temperature.setPoints({{0.5f, 373.15f}, {2.5f, 293.15f}}));

    float value = -1;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationResult::Valid),
                      static_cast<int>(pressure.evaluate(0.5f, value)));
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 0.0f, value);
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationResult::Valid),
                      static_cast<int>(pressure.evaluate(2.25f, value)));
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 500000.0f, value);
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationResult::Valid),
                      static_cast<int>(pressure.evaluate(3.0f, value)));
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 800000.0f, value);
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationResult::Valid),
                      static_cast<int>(temperature.evaluate(1.5f, value)));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 333.15f, value);
}

void test_unconfigured_invalid_and_out_of_range_never_produce_a_value() {
    SenderCalibration calibration;
    float value = 42.0f;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationResult::Unconfigured),
                      static_cast<int>(calibration.evaluate(1.0f, value)));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 42.0f, value);
    TEST_ASSERT_TRUE(calibration.setPoints({{0.5f, 10.0f}, {2.0f, 20.0f}}));
    for (float input : {-1.0f, std::numeric_limits<float>::infinity(),
                        std::numeric_limits<float>::quiet_NaN()}) {
        TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationResult::InvalidInput),
                          static_cast<int>(calibration.evaluate(input, value)));
        TEST_ASSERT_FLOAT_WITHIN(0.001f, 42.0f, value);
    }
    for (float input : {0.49f, 2.01f}) {
        TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationResult::OutOfRange),
                          static_cast<int>(calibration.evaluate(input, value)));
        TEST_ASSERT_FLOAT_WITHIN(0.001f, 42.0f, value);
    }
}

void test_invalid_points_preserve_previous_curve_and_empty_clears() {
    SenderCalibration calibration;
    TEST_ASSERT_TRUE(calibration.setPoints({{1.0f, 10.0f}, {2.0f, 20.0f}}));
    TEST_ASSERT_FALSE(calibration.setPoints({{1.0f, 10.0f}}));
    TEST_ASSERT_FALSE(calibration.setPoints({{1.0f, 10.0f}, {1.0f, 20.0f}}));
    TEST_ASSERT_FALSE(calibration.setPoints({{2.0f, 10.0f}, {1.0f, 20.0f}}));
    TEST_ASSERT_FALSE(calibration.setPoints({{-1.0f, 10.0f}, {1.0f, 20.0f}}));
    TEST_ASSERT_FALSE(calibration.setPoints({{1.0f, -1.0f}, {2.0f, 20.0f}}));
    TEST_ASSERT_FALSE(calibration.setPoints({{1.0f, 10.0f},
                                             {2.0f, std::numeric_limits<float>::infinity()}}));
    TEST_ASSERT_FALSE(calibration.setPoints(std::vector<SenderCalibrationPoint>(33, {1.0f, 1.0f})));
    float value = 0;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationResult::Valid),
                      static_cast<int>(calibration.evaluate(1.5f, value)));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 15.0f, value);
    TEST_ASSERT_TRUE(calibration.setPoints({}));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationResult::Unconfigured),
                      static_cast<int>(calibration.evaluate(1.5f, value)));
}

int runTests() {
    UNITY_BEGIN();
    RUN_TEST(test_interpolates_increasing_and_decreasing_curves);
    RUN_TEST(test_unconfigured_invalid_and_out_of_range_never_produce_a_value);
    RUN_TEST(test_invalid_points_preserve_previous_curve_and_empty_clears);
    return UNITY_END();
}

#ifdef ARDUINO
void setup() {
    delay(2000);
    runTests();
}

void loop() {}
#else
int main() {
    return runTests();
}
#endif
