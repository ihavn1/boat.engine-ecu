#include <cmath>
#include <limits>
#include <vector>

#ifdef ARDUINO
#include <Arduino.h>
#endif

#include <unity.h>

#include "sender_calibration.h"
#include "sender_calibration_settings.h"
#include "sender_reading.h"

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

class FakeCalibrationStore : public SenderCalibrationStore {
public:
    bool store(const SenderCalibration& calibration) override {
        ++attempts;
        if (fail) {
            return false;
        }
        stored = calibration;
        return true;
    }

    bool fail = false;
    int attempts = 0;
    SenderCalibration stored;
};

void test_configuration_validates_and_persists_before_applying() {
    SenderCalibration calibration;
    TEST_ASSERT_TRUE(calibration.setPoints({{0.5f, 10.0f}, {2.0f, 20.0f}}));
    FakeCalibrationStore store;
    JsonDocument document;

    const char* invalid[] = {
        R"({})",
        R"({"samples":{}})",
        R"({"samples":[{"input":1}]})",
        R"({"samples":[{"input":"1","output":2},{"input":2,"output":3}]})",
        R"({"samples":[{"input":1,"output":2},{"input":1,"output":3}]})"
    };
    for (const char* json : invalid) {
        document.clear();
        TEST_ASSERT_FALSE(deserializeJson(document, json));
        TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationUpdateResult::Invalid),
                          static_cast<int>(updateSenderCalibration(
                              document.as<JsonObjectConst>(), calibration, store)));
    }
    TEST_ASSERT_EQUAL(0, store.attempts);

    document.clear();
    TEST_ASSERT_FALSE(deserializeJson(document,
        R"({"samples":[{"input":0.5,"output":100000},{"input":2,"output":400000}]})"));
    store.fail = true;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationUpdateResult::StorageError),
                      static_cast<int>(updateSenderCalibration(
                          document.as<JsonObjectConst>(), calibration, store)));
    float value = 0;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationResult::Valid),
                      static_cast<int>(calibration.evaluate(0.5f, value)));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 10.0f, value);

    store.fail = false;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationUpdateResult::Applied),
                      static_cast<int>(updateSenderCalibration(
                          document.as<JsonObjectConst>(), calibration, store)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationResult::Valid),
                      static_cast<int>(store.stored.evaluate(1.25f, value)));
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 250000.0f, value);
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationResult::Valid),
                      static_cast<int>(calibration.evaluate(1.25f, value)));
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 250000.0f, value);
}

void test_configuration_round_trip_and_clear() {
    SenderCalibration calibration;
    TEST_ASSERT_TRUE(calibration.setPoints({{0.5f, 373.15f}, {2.5f, 293.15f}}));
    JsonDocument document;
    JsonObject object = document.to<JsonObject>();
    TEST_ASSERT_TRUE(senderCalibrationToJson(object, calibration));
    SenderCalibration restored;
    TEST_ASSERT_TRUE(senderCalibrationFromJson(document.as<JsonObjectConst>(), restored));
    float value = 0;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationResult::Valid),
                      static_cast<int>(restored.evaluate(1.5f, value)));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 333.15f, value);

    document.clear();
    TEST_ASSERT_FALSE(deserializeJson(document, R"({"samples":[]})"));
    FakeCalibrationStore store;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationUpdateResult::Applied),
                      static_cast<int>(updateSenderCalibration(
                          document.as<JsonObjectConst>(), restored, store)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationResult::Unconfigured),
                      static_cast<int>(restored.evaluate(1.0f, value)));
}

void test_numeric_form_round_trip_validation_and_clear() {
    SenderCalibration calibration;
    TEST_ASSERT_TRUE(calibration.setPoints({{0.5f, 10.0f}, {2.0f, 20.0f}}));
    JsonDocument form_document;
    JsonObject form = form_document.to<JsonObject>();
    TEST_ASSERT_TRUE(senderCalibrationToForm(form, calibration, true));
    TEST_ASSERT_EQUAL(2, form["pointCount"].as<int>());
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.5f, form["input1"].as<float>());
    TEST_ASSERT_TRUE(form["input6"].is<float>());

    JsonDocument converted;
    JsonObject object = converted.to<JsonObject>();
    TEST_ASSERT_TRUE(senderCalibrationFormToJson(form, object, true));
    FakeCalibrationStore store;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationUpdateResult::Applied),
                      static_cast<int>(updateSenderCalibration(object, calibration, store)));
    float value = 0;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationResult::Valid),
                      static_cast<int>(calibration.evaluate(1.25f, value)));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 15.0f, value);

    form["pointCount"] = 1;
    converted.clear();
    object = converted.to<JsonObject>();
    TEST_ASSERT_TRUE(senderCalibrationFormToJson(form, object, true));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationUpdateResult::Invalid),
                      static_cast<int>(updateSenderCalibration(object, calibration, store)));
    form["pointCount"] = 33;
    converted.clear();
    object = converted.to<JsonObject>();
    TEST_ASSERT_FALSE(senderCalibrationFormToJson(form, object, true));
    form["pointCount"] = 2;
    form.remove("output2");
    TEST_ASSERT_FALSE(senderCalibrationFormToJson(form, object, true));

    form["pointCount"] = 0;
    converted.clear();
    object = converted.to<JsonObject>();
    TEST_ASSERT_TRUE(senderCalibrationFormToJson(form, object, true));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationUpdateResult::Applied),
                      static_cast<int>(updateSenderCalibration(object, calibration, store)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationResult::Unconfigured),
                      static_cast<int>(calibration.evaluate(1.25f, value)));
}

void test_numeric_form_preserves_larger_existing_curve() {
    std::vector<SenderCalibrationPoint> points;
    for (unsigned int i = 0; i < 8; ++i) {
        points.push_back({static_cast<float>(i), static_cast<float>(i * 10)});
    }
    SenderCalibration calibration;
    TEST_ASSERT_TRUE(calibration.setPoints(points));
    JsonDocument form_document;
    JsonObject form = form_document.to<JsonObject>();
    TEST_ASSERT_TRUE(senderCalibrationToForm(form, calibration, true));
    TEST_ASSERT_EQUAL(8, form["pointCount"].as<int>());
    TEST_ASSERT_FLOAT_WITHIN(0.00001f, 70.0f / 6894.757293168f, form["output8"].as<float>());
    JsonDocument converted;
    JsonObject object = converted.to<JsonObject>();
    TEST_ASSERT_TRUE(senderCalibrationFormToJson(form, object, true));
    SenderCalibration restored;
    TEST_ASSERT_TRUE(senderCalibrationFromJson(object, restored));
    TEST_ASSERT_EQUAL(8, restored.points().size());

    JsonDocument schema_document;
    JsonObject schema = schema_document.to<JsonObject>();
    TEST_ASSERT_TRUE(senderCalibrationFormSchema(schema, false, 8));
    TEST_ASSERT_EQUAL(8, schema["properties"]["pointCount"]["maximum"].as<int>());
    TEST_ASSERT_EQUAL_STRING("Point 1 - ADC voltage (V)",
                             schema["properties"]["input1"]["title"].as<const char*>());
    TEST_ASSERT_EQUAL_STRING("Point 8 - temperature (degrees C)",
                             schema["properties"]["output8"]["title"].as<const char*>());
}

void test_numeric_form_converts_psi_and_celsius() {
    JsonDocument form_document;
    TEST_ASSERT_FALSE(deserializeJson(form_document,
        R"({"pointCount":2,"input1":0.5,"output1":10,"input2":1.5,"output2":20})"));
    JsonDocument converted;
    JsonObject object = converted.to<JsonObject>();
    TEST_ASSERT_TRUE(senderCalibrationFormToJson(form_document.as<JsonObjectConst>(), object, true));
    SenderCalibration pressure;
    TEST_ASSERT_TRUE(senderCalibrationFromJson(object, pressure));
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 68947.57f, pressure.points()[0].value);
    JsonDocument form_round_trip;
    JsonObject pressure_form = form_round_trip.to<JsonObject>();
    TEST_ASSERT_TRUE(senderCalibrationToForm(pressure_form, pressure, true));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 10.0f, pressure_form["output1"].as<float>());

    form_document["output1"] = -10;
    form_document["output2"] = 20;
    converted.clear();
    object = converted.to<JsonObject>();
    TEST_ASSERT_TRUE(senderCalibrationFormToJson(form_document.as<JsonObjectConst>(), object, false));
    SenderCalibration temperature;
    TEST_ASSERT_TRUE(senderCalibrationFromJson(object, temperature));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 263.15f, temperature.points()[0].value);
    form_round_trip.clear();
    JsonObject temperature_form = form_round_trip.to<JsonObject>();
    TEST_ASSERT_TRUE(senderCalibrationToForm(temperature_form, temperature, false));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, -10.0f, temperature_form["output1"].as<float>());

    form_document["output1"] = -274;
    converted.clear();
    object = converted.to<JsonObject>();
    TEST_ASSERT_TRUE(senderCalibrationFormToJson(form_document.as<JsonObjectConst>(), object, false));
    TEST_ASSERT_FALSE(senderCalibrationFromJson(object, temperature));
}

void test_sender_reading_requires_validation_and_known_input_health() {
    SenderRatioCalibration calibration;
    TEST_ASSERT_TRUE(calibration.setPoints({{0.5f, 1.0f, 100000.0f}, {1.5f, 1.0f, 300000.0f}}));
    Ads1115Sample sample;
    sample.status = Ads1115SampleStatus::Valid;
    sample.raw = 8000;
    sample.timestamp_ms = 100;
    Ads1115Sample reference = sample;
    SenderReadingGate gate;
    float value = 42.0f;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::Disabled),
                      static_cast<int>(evaluateSenderReading(gate, sample, reference, 100, calibration, value)));
    gate.enabled = true;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::InterfaceUnverified),
                      static_cast<int>(evaluateSenderReading(gate, sample, reference, 100, calibration, value)));
    gate.interface_validated = true;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::CalibrationUnverified),
                      static_cast<int>(evaluateSenderReading(gate, sample, reference, 100, calibration, value)));
    gate.calibration_validated = true;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::InputUnknown),
                      static_cast<int>(evaluateSenderReading(gate, sample, reference, 100, calibration, value)));
    gate.input_quality = SenderInputQuality::Fault;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::InputFault),
                      static_cast<int>(evaluateSenderReading(gate, sample, reference, 100, calibration, value)));
    gate.input_quality = SenderInputQuality::Validated;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::ReferenceUnknown),
                      static_cast<int>(evaluateSenderReading(gate, sample, reference, 100, calibration, value)));
    gate.reference_quality = SenderInputQuality::Fault;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::ReferenceFault),
                      static_cast<int>(evaluateSenderReading(gate, sample, reference, 100, calibration, value)));
    gate.reference_quality = SenderInputQuality::Validated;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::InvalidConfiguration),
                      static_cast<int>(evaluateSenderReading(gate, sample, reference, 100, calibration, value)));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 42.0f, value);
    gate.max_sample_age_ms = 500;
    gate.max_pair_skew_ms = 100;
    gate.reference_limits_validated = true;
    gate.reference_min_voltage = 0.5f;
    gate.reference_max_voltage = 2.0f;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::InvalidConfiguration),
                      static_cast<int>(evaluateSenderReading(gate, sample, reference, 100, calibration, value)));
    gate.sample_timing_validated = true;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::Valid),
                      static_cast<int>(evaluateSenderReading(gate, sample, reference, 100, calibration, value)));
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 200000.0f, value);
}

void test_sender_reading_rejects_unavailable_invalid_stale_and_out_of_range() {
    SenderRatioCalibration calibration;
    TEST_ASSERT_TRUE(calibration.setPoints({{0.5f, 1.0f, 10.0f}, {1.5f, 1.0f, 20.0f}}));
    SenderReadingGate gate;
    gate.enabled = true;
    gate.interface_validated = true;
    gate.calibration_validated = true;
    gate.input_quality = SenderInputQuality::Validated;
    gate.reference_quality = SenderInputQuality::Validated;
    gate.reference_limits_validated = true;
    gate.sample_timing_validated = true;
    gate.reference_min_voltage = 0.5f;
    gate.reference_max_voltage = 2.0f;
    gate.max_sample_age_ms = 500;
    gate.max_pair_skew_ms = 100;
    Ads1115Sample sample;
    Ads1115Sample reference;
    reference.status = Ads1115SampleStatus::Valid;
    reference.raw = 8000;
    reference.timestamp_ms = 100;
    float value = 42.0f;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::SampleUnavailable),
                      static_cast<int>(evaluateSenderReading(gate, sample, reference, 100, calibration, value)));
    sample.status = Ads1115SampleStatus::Invalid;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::SampleInvalid),
                      static_cast<int>(evaluateSenderReading(gate, sample, reference, 100, calibration, value)));
    sample.status = Ads1115SampleStatus::Valid;
    sample.raw = -1;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::SampleInvalid),
                      static_cast<int>(evaluateSenderReading(gate, sample, reference, 100, calibration, value)));
    sample.raw = 0x7fff;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::SampleInvalid),
                      static_cast<int>(evaluateSenderReading(gate, sample, reference, 100, calibration, value)));
    sample.raw = 8000;
    sample.timestamp_ms = 100;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::SampleStale),
                      static_cast<int>(evaluateSenderReading(gate, sample, reference, 600, calibration, value)));
    sample.raw = 2000;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::OutsideCalibration),
                      static_cast<int>(evaluateSenderReading(gate, sample, reference, 100, calibration, value)));
    sample.raw = 8000;
    SenderRatioCalibration empty;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::CalibrationMissing),
                      static_cast<int>(evaluateSenderReading(gate, sample, reference, 100, empty, value)));
    reference.status = Ads1115SampleStatus::Unavailable;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::ReferenceUnavailable),
                      static_cast<int>(evaluateSenderReading(gate, sample, reference, 100, calibration, value)));
    reference.status = Ads1115SampleStatus::Valid;
    reference.raw = 0;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::ReferenceInvalid),
                      static_cast<int>(evaluateSenderReading(gate, sample, reference, 100, calibration, value)));
    reference.raw = 1;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::ReferenceOutOfRange),
                      static_cast<int>(evaluateSenderReading(gate, sample, reference, 100, calibration, value)));
    reference.raw = 0x7fff;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::ReferenceInvalid),
                      static_cast<int>(evaluateSenderReading(gate, sample, reference, 100, calibration, value)));
    reference.raw = 8000;
    reference.timestamp_ms = 0;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::ReferenceStale),
                      static_cast<int>(evaluateSenderReading(gate, sample, reference, 500, calibration, value)));
    reference.timestamp_ms = 1;
    sample.timestamp_ms = 102;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::SamplesTooFarApart),
                      static_cast<int>(evaluateSenderReading(gate, sample, reference, 202, calibration, value)));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 42.0f, value);
}

void test_sender_reading_uses_independent_curves_and_wrap_safe_age() {
    SenderRatioCalibration pressure;
    SenderRatioCalibration temperature;
    TEST_ASSERT_TRUE(pressure.setPoints({{0.5f, 1.0f, 100000.0f}, {1.5f, 1.0f, 300000.0f}}));
    TEST_ASSERT_TRUE(temperature.setPoints({{0.5f, 1.0f, 373.15f}, {1.5f, 1.0f, 293.15f}}));
    SenderReadingGate gate;
    gate.enabled = true;
    gate.interface_validated = true;
    gate.calibration_validated = true;
    gate.input_quality = SenderInputQuality::Validated;
    gate.reference_quality = SenderInputQuality::Validated;
    gate.reference_limits_validated = true;
    gate.sample_timing_validated = true;
    gate.reference_min_voltage = 0.5f;
    gate.reference_max_voltage = 2.0f;
    gate.max_sample_age_ms = 100;
    gate.max_pair_skew_ms = 50;
    Ads1115Sample sample;
    sample.status = Ads1115SampleStatus::Valid;
    sample.raw = 8000;
    sample.timestamp_ms = 0xfffffff0;
    Ads1115Sample reference = sample;
    reference.timestamp_ms = 0x00000005;
    float pressure_value = 0;
    float temperature_value = 0;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::Valid),
                      static_cast<int>(evaluateSenderReading(gate, sample, reference, 0x10, pressure, pressure_value)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::Valid),
                      static_cast<int>(evaluateSenderReading(gate, sample, reference, 0x10, temperature, temperature_value)));
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 200000.0f, pressure_value);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 333.15f, temperature_value);
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::SampleStale),
                      static_cast<int>(evaluateSenderReading(gate, sample, reference, 0x54, pressure, pressure_value)));
}

class FakeCalibrationSlots : public SenderCalibrationSlots {
public:
    SenderCalibrationSlotRead read(int slot, std::string& content) override {
        if (read_error[slot]) {
            return SenderCalibrationSlotRead::Error;
        }
        if (!exists[slot]) {
            return SenderCalibrationSlotRead::Missing;
        }
        content = data[slot];
        return SenderCalibrationSlotRead::Found;
    }

    bool write(int slot, const std::string& content) override {
        exists[slot] = true;
        data[slot] = fail_write || corrupt_write
            ? content.substr(0, content.size() / 2) : content;
        return !fail_write;
    }

    bool exists[2] = {false, false};
    bool read_error[2] = {false, false};
    bool fail_write = false;
    bool corrupt_write = false;
    std::string data[2];
};

void test_journal_restores_latest_and_recovers_corrupt_slot() {
    FakeCalibrationSlots slots;
    SenderCalibrationJournal journal(slots);
    SenderCalibration calibration;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationLoadResult::Empty),
                      static_cast<int>(journal.load(calibration)));
    TEST_ASSERT_TRUE(calibration.setPoints({{1.0f, 10.0f}, {2.0f, 20.0f}}));
    TEST_ASSERT_TRUE(journal.store(calibration));
    TEST_ASSERT_TRUE(calibration.setPoints({{1.0f, 30.0f}, {2.0f, 40.0f}}));
    TEST_ASSERT_TRUE(journal.store(calibration));

    SenderCalibration restored;
    SenderCalibrationJournal restarted(slots);
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationLoadResult::Loaded),
                      static_cast<int>(restarted.load(restored)));
    float value = 0;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationResult::Valid),
                      static_cast<int>(restored.evaluate(1.5f, value)));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 35.0f, value);

    slots.data[1] = R"({"generation":2,"samples":[)";
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationLoadResult::Recovered),
                      static_cast<int>(restarted.load(restored)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationResult::Valid),
                      static_cast<int>(restored.evaluate(1.5f, value)));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 15.0f, value);

    slots.read_error[0] = true;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationLoadResult::Error),
                      static_cast<int>(restarted.load(restored)));
    TEST_ASSERT_FALSE(restarted.persisted());
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationResult::Unconfigured),
                      static_cast<int>(restored.evaluate(1.5f, value)));
}

void test_journal_failed_write_preserves_previous_curve_on_restart() {
    FakeCalibrationSlots slots;
    SenderCalibrationJournal journal(slots);
    SenderCalibration calibration;
    TEST_ASSERT_TRUE(calibration.setPoints({{1.0f, 10.0f}, {2.0f, 20.0f}}));
    TEST_ASSERT_TRUE(journal.store(calibration));

    JsonDocument document;
    TEST_ASSERT_FALSE(deserializeJson(document,
        R"({"samples":[{"input":1,"output":30},{"input":2,"output":40}]})"));
    slots.fail_write = true;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationUpdateResult::StorageError),
                      static_cast<int>(updateSenderCalibration(
                          document.as<JsonObjectConst>(), calibration, journal)));
    float value = 0;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationResult::Valid),
                      static_cast<int>(calibration.evaluate(1.5f, value)));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 15.0f, value);

    SenderCalibrationJournal restarted(slots);
    SenderCalibration restored;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationLoadResult::Recovered),
                      static_cast<int>(restarted.load(restored)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationResult::Valid),
                      static_cast<int>(restored.evaluate(1.5f, value)));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 15.0f, value);

    slots.fail_write = false;
    slots.corrupt_write = true;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationUpdateResult::StorageError),
                      static_cast<int>(updateSenderCalibration(
                          document.as<JsonObjectConst>(), restored, restarted)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationResult::Valid),
                      static_cast<int>(restored.evaluate(1.5f, value)));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 15.0f, value);

    slots.corrupt_write = false;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationUpdateResult::Applied),
                      static_cast<int>(updateSenderCalibration(
                          document.as<JsonObjectConst>(), restored, restarted)));
    SenderCalibrationJournal restarted_again(slots);
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationLoadResult::Loaded),
                      static_cast<int>(restarted_again.load(restored)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationResult::Valid),
                      static_cast<int>(restored.evaluate(1.5f, value)));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 35.0f, value);

    document.clear();
    TEST_ASSERT_FALSE(deserializeJson(document, R"({"samples":[]})"));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationUpdateResult::Applied),
                      static_cast<int>(updateSenderCalibration(
                          document.as<JsonObjectConst>(), restored, restarted_again)));
    SenderCalibrationJournal after_clear(slots);
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationLoadResult::Loaded),
                      static_cast<int>(after_clear.load(restored)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationResult::Unconfigured),
                      static_cast<int>(restored.evaluate(1.5f, value)));
}

void test_ratio_calibration_form_persists_both_voltages_and_converts_units() {
    JsonDocument form_document;
    TEST_ASSERT_FALSE(deserializeJson(form_document,
        R"({"pointCount":2,"input1":1.5,"reference1":2,"output1":10,"input2":1.2,"reference2":1,"output2":20})"));
    JsonDocument converted;
    JsonObject object = converted.to<JsonObject>();
    TEST_ASSERT_TRUE(senderRatioCalibrationFormToJson(form_document.as<JsonObjectConst>(), object, true));

    FakeCalibrationSlots slots;
    SenderRatioCalibrationJournal journal(slots);
    SenderRatioCalibration calibration;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationLoadResult::Empty),
                      static_cast<int>(journal.load(calibration)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationUpdateResult::Applied),
                      static_cast<int>(updateSenderRatioCalibration(object, calibration, journal)));
    float value = 0;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationResult::Valid),
                      static_cast<int>(calibration.evaluate(0.975f, value)));
    TEST_ASSERT_FLOAT_WITHIN(0.2f, 15.0f * 6894.757293168f, value);

    SenderRatioCalibration restored;
    SenderRatioCalibrationJournal rebooted(slots);
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationLoadResult::Loaded),
                      static_cast<int>(rebooted.load(restored)));
    JsonDocument round_trip;
    JsonObject result = round_trip.to<JsonObject>();
    TEST_ASSERT_TRUE(senderRatioCalibrationToForm(result, restored, true));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.5f, result["input1"].as<float>());
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 2.0f, result["reference1"].as<float>());
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.2f, result["input2"].as<float>());
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.0f, result["reference2"].as<float>());
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 20.0f, result["output2"].as<float>());
    JsonDocument schema_document;
    JsonObject schema = schema_document.to<JsonObject>();
    TEST_ASSERT_TRUE(senderRatioCalibrationFormSchema(schema, true, 2));
    TEST_ASSERT_EQUAL_STRING("Point 1 - A2 ADC voltage (V)",
                             schema["properties"]["reference1"]["title"].as<const char*>());
    std::string serialized_schema;
    serializeJson(schema, serialized_schema);
    TEST_ASSERT_TRUE(serialized_schema.find("\"input1\"") < serialized_schema.find("\"reference1\""));
    TEST_ASSERT_TRUE(serialized_schema.find("\"reference1\"") < serialized_schema.find("\"output1\""));
    TEST_ASSERT_TRUE(serialized_schema.find("\"output1\"") < serialized_schema.find("\"input2\""));
}

void test_ratio_calibration_rejects_bad_points_and_preserves_previous() {
    SenderRatioCalibration calibration;
    TEST_ASSERT_TRUE(calibration.setPoints({{0.5f, 1.0f, 10.0f}, {1.5f, 1.0f, 20.0f}}));
    TEST_ASSERT_FALSE(calibration.setPoints({{1.0f, 0.0f, 10.0f}, {2.0f, 1.0f, 20.0f}}));
    TEST_ASSERT_FALSE(calibration.setPoints({{1.0f, 1.0f, 10.0f}, {2.0f, 2.0f, 20.0f}}));
    TEST_ASSERT_FALSE(calibration.setPoints({{1.0f, 1.0f, 10.0f}}));
    TEST_ASSERT_FALSE(calibration.setPoints({
        {std::numeric_limits<float>::max(), std::numeric_limits<float>::min(), 10.0f},
        {2.0f, 1.0f, 20.0f}}));
    float value = 42;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationResult::Valid),
                      static_cast<int>(calibration.evaluate(1.0f, value)));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 15.0f, value);

    JsonDocument form;
    TEST_ASSERT_FALSE(deserializeJson(form,
        R"({"pointCount":2,"input1":0.5,"reference1":1,"output1":10,"input2":1.5,"output2":20})"));
    JsonDocument converted;
    JsonObject object = converted.to<JsonObject>();
    TEST_ASSERT_FALSE(senderRatioCalibrationFormToJson(form.as<JsonObjectConst>(), object, true));
    JsonDocument invalid;
    TEST_ASSERT_FALSE(deserializeJson(invalid,
        R"({"version":2,"samples":[{"input":0.5,"reference":1,"output":10},{"input":1.5,"reference":1,"output":20}]})"));
    TEST_ASSERT_FALSE(senderRatioCalibrationFromJson(invalid.as<JsonObjectConst>(), calibration));
}

void test_ratio_temperature_form_round_trips_and_can_clear() {
    JsonDocument form;
    TEST_ASSERT_FALSE(deserializeJson(form,
        R"({"pointCount":2,"input1":0.5,"reference1":1,"output1":-10,"input2":1.5,"reference2":1,"output2":20})"));
    JsonDocument converted;
    JsonObject object = converted.to<JsonObject>();
    TEST_ASSERT_TRUE(senderRatioCalibrationFormToJson(form.as<JsonObjectConst>(), object, false));
    FakeCalibrationSlots slots;
    SenderRatioCalibrationJournal journal(slots);
    SenderRatioCalibration calibration;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationLoadResult::Empty),
                      static_cast<int>(journal.load(calibration)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationUpdateResult::Applied),
                      static_cast<int>(updateSenderRatioCalibration(object, calibration, journal)));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 263.15f, calibration.points()[0].value);
    JsonDocument round_trip;
    JsonObject result = round_trip.to<JsonObject>();
    TEST_ASSERT_TRUE(senderRatioCalibrationToForm(result, calibration, false));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, -10.0f, result["output1"].as<float>());

    form["pointCount"] = 0;
    converted.clear();
    object = converted.to<JsonObject>();
    TEST_ASSERT_TRUE(senderRatioCalibrationFormToJson(form.as<JsonObjectConst>(), object, false));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationUpdateResult::Applied),
                      static_cast<int>(updateSenderRatioCalibration(object, calibration, journal)));
    SenderRatioCalibrationJournal rebooted(slots);
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationLoadResult::Loaded),
                      static_cast<int>(rebooted.load(calibration)));
    float value = 42;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationResult::Unconfigured),
                      static_cast<int>(calibration.evaluate(1.0f, value)));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 42, value);
}

void test_ratio_calibration_preserves_diagnostic_precision_and_rejects_loss() {
    FakeCalibrationSlots slots;
    SenderRatioCalibrationJournal journal(slots);
    SenderRatioCalibration calibration;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationLoadResult::Empty),
                      static_cast<int>(journal.load(calibration)));
    JsonDocument document;
    JsonObject object = document.to<JsonObject>();
    object["version"] = 1;
    JsonArray samples = object["samples"].to<JsonArray>();
    JsonObject first = samples.add<JsonObject>();
    first["input"] = std::nextafter(0.5f, 1.0f);
    first["reference"] = 1.0f;
    first["output"] = 10.0f;
    JsonObject second = samples.add<JsonObject>();
    second["input"] = 1.5f;
    second["reference"] = 1.0f;
    second["output"] = 20.0f;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationUpdateResult::Invalid),
                      static_cast<int>(updateSenderRatioCalibration(object, calibration, journal)));
    TEST_ASSERT_FALSE(slots.exists[0]);

    first["input"] = 0.500125f;
    first["reference"] = 1.595125f;
    second["input"] = 1.5952f;
    second["reference"] = 1.594875f;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationUpdateResult::Applied),
                      static_cast<int>(updateSenderRatioCalibration(object, calibration, journal)));
    SenderRatioCalibrationJournal rebooted(slots);
    SenderRatioCalibration restored;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationLoadResult::Loaded),
                      static_cast<int>(rebooted.load(restored)));
    TEST_ASSERT_EQUAL_FLOAT(0.500125f, restored.points()[0].sender_voltage);
    TEST_ASSERT_EQUAL_FLOAT(1.595125f, restored.points()[0].reference_voltage);
    TEST_ASSERT_EQUAL_FLOAT(1.5952f, restored.points()[1].sender_voltage);
    TEST_ASSERT_EQUAL_FLOAT(1.594875f, restored.points()[1].reference_voltage);
}

void test_ratio_journal_rejects_legacy_corrupt_or_unreadable_records() {
    FakeCalibrationSlots slots;
    slots.exists[0] = true;
    slots.data[0] = R"({"generation":1,"samples":[{"input":0.5,"output":10},{"input":1.5,"output":20}]})";
    const std::string legacy = slots.data[0];
    SenderRatioCalibrationJournal journal(slots);
    SenderRatioCalibration calibration;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationLoadResult::Error),
                      static_cast<int>(journal.load(calibration)));
    TEST_ASSERT_FALSE(journal.store(calibration));
    TEST_ASSERT_EQUAL_STRING(legacy.c_str(), slots.data[0].c_str());

    FakeCalibrationSlots ratio_slots;
    SenderRatioCalibrationJournal good(ratio_slots);
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationLoadResult::Empty),
                      static_cast<int>(good.load(calibration)));
    TEST_ASSERT_TRUE(calibration.setPoints({{0.5f, 1.0f, 10.0f}, {1.5f, 1.0f, 20.0f}}));
    TEST_ASSERT_TRUE(good.store(calibration));
    TEST_ASSERT_TRUE(good.store(calibration));
    ratio_slots.data[1] = R"({"generation":2,"version":2,"samples":[]})";
    SenderRatioCalibrationJournal rebooted(ratio_slots);
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationLoadResult::Error),
                      static_cast<int>(rebooted.load(calibration)));
    TEST_ASSERT_FALSE(rebooted.store(calibration));
    ratio_slots.read_error[1] = true;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationLoadResult::Error),
                      static_cast<int>(rebooted.load(calibration)));
}

void test_ratio_journal_failed_write_does_not_apply_or_retry() {
    FakeCalibrationSlots slots;
    SenderRatioCalibrationJournal journal(slots);
    SenderRatioCalibration calibration;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationLoadResult::Empty),
                      static_cast<int>(journal.load(calibration)));
    TEST_ASSERT_TRUE(calibration.setPoints({{0.5f, 1.0f, 10.0f}, {1.5f, 1.0f, 20.0f}}));
    TEST_ASSERT_TRUE(journal.store(calibration));
    JsonDocument update;
    TEST_ASSERT_FALSE(deserializeJson(update,
        R"({"version":1,"samples":[{"input":0.5,"reference":1,"output":100},{"input":1.5,"reference":1,"output":200}]})"));
    slots.fail_write = true;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationUpdateResult::StorageError),
                      static_cast<int>(updateSenderRatioCalibration(
                          update.as<JsonObjectConst>(), calibration, journal)));
    float value = 0;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationResult::Valid),
                      static_cast<int>(calibration.evaluate(1.0f, value)));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 15.0f, value);
    slots.fail_write = false;
    TEST_ASSERT_FALSE(journal.store(calibration));
    SenderRatioCalibrationJournal rebooted(slots);
    TEST_ASSERT_EQUAL(static_cast<int>(SenderCalibrationLoadResult::Error),
                      static_cast<int>(rebooted.load(calibration)));
}

void test_ratio_reading_compensates_proportional_changes_only() {
    SenderRatioCalibration calibration;
    TEST_ASSERT_TRUE(calibration.setPoints({{0.5f, 1.0f, 10.0f}, {1.5f, 1.0f, 20.0f}}));
    SenderReadingGate gate;
    gate.enabled = gate.interface_validated = gate.calibration_validated = true;
    gate.input_quality = gate.reference_quality = SenderInputQuality::Validated;
    gate.reference_limits_validated = gate.sample_timing_validated = true;
    gate.reference_min_voltage = 0.5f;
    gate.reference_max_voltage = 2.0f;
    gate.max_sample_age_ms = 100;
    gate.max_pair_skew_ms = 20;
    Ads1115Sample sender;
    sender.status = Ads1115SampleStatus::Valid;
    sender.raw = 8000;
    sender.timestamp_ms = 100;
    Ads1115Sample reference = sender;
    float original = 0;
    float result = 0;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::Valid),
                      static_cast<int>(evaluateSenderReading(gate, sender, reference, 100, calibration, original)));
    sender.raw = reference.raw = 12000;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::Valid),
                      static_cast<int>(evaluateSenderReading(gate, sender, reference, 100, calibration, result)));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, original, result);
    sender.raw = 8000;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::Valid),
                      static_cast<int>(evaluateSenderReading(gate, sender, reference, 100, calibration, result)));
    TEST_ASSERT_TRUE(result < original);
}

void test_ratio_reference_limits_and_pair_skew_boundaries() {
    SenderRatioCalibration calibration;
    TEST_ASSERT_TRUE(calibration.setPoints({{0.5f, 1.0f, 10.0f}, {1.5f, 1.0f, 20.0f}}));
    SenderReadingGate gate;
    gate.enabled = gate.interface_validated = gate.calibration_validated = true;
    gate.input_quality = gate.reference_quality = SenderInputQuality::Validated;
    gate.reference_limits_validated = gate.sample_timing_validated = true;
    gate.reference_min_voltage = 0.5f;
    gate.reference_max_voltage = 1.5f;
    gate.max_sample_age_ms = 500;
    gate.max_pair_skew_ms = 100;
    Ads1115Sample sender;
    sender.status = Ads1115SampleStatus::Valid;
    sender.raw = 4000;
    sender.timestamp_ms = 200;
    Ads1115Sample reference = sender;
    reference.timestamp_ms = 100;
    float value = 42;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::Valid),
                      static_cast<int>(evaluateSenderReading(gate, sender, reference, 200, calibration, value)));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 15, value);
    reference.timestamp_ms = 99;
    value = 42;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::SamplesTooFarApart),
                      static_cast<int>(evaluateSenderReading(gate, sender, reference, 200, calibration, value)));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 42, value);
    reference.timestamp_ms = 200;
    reference.raw = 12001;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::ReferenceOutOfRange),
                      static_cast<int>(evaluateSenderReading(gate, sender, reference, 200, calibration, value)));
    reference.raw = 12000;
    sender.raw = 12000;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::Valid),
                      static_cast<int>(evaluateSenderReading(gate, sender, reference, 200, calibration, value)));
    gate.reference_min_voltage = std::numeric_limits<float>::quiet_NaN();
    value = 42;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderReadingStatus::InvalidConfiguration),
                      static_cast<int>(evaluateSenderReading(gate, sender, reference, 200, calibration, value)));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 42, value);
}

int runTests() {
    UNITY_BEGIN();
    RUN_TEST(test_interpolates_increasing_and_decreasing_curves);
    RUN_TEST(test_unconfigured_invalid_and_out_of_range_never_produce_a_value);
    RUN_TEST(test_invalid_points_preserve_previous_curve_and_empty_clears);
    RUN_TEST(test_configuration_validates_and_persists_before_applying);
    RUN_TEST(test_configuration_round_trip_and_clear);
    RUN_TEST(test_numeric_form_round_trip_validation_and_clear);
    RUN_TEST(test_numeric_form_preserves_larger_existing_curve);
    RUN_TEST(test_numeric_form_converts_psi_and_celsius);
    RUN_TEST(test_sender_reading_requires_validation_and_known_input_health);
    RUN_TEST(test_sender_reading_rejects_unavailable_invalid_stale_and_out_of_range);
    RUN_TEST(test_sender_reading_uses_independent_curves_and_wrap_safe_age);
    RUN_TEST(test_journal_restores_latest_and_recovers_corrupt_slot);
    RUN_TEST(test_journal_failed_write_preserves_previous_curve_on_restart);
    RUN_TEST(test_ratio_calibration_form_persists_both_voltages_and_converts_units);
    RUN_TEST(test_ratio_calibration_rejects_bad_points_and_preserves_previous);
    RUN_TEST(test_ratio_temperature_form_round_trips_and_can_clear);
    RUN_TEST(test_ratio_calibration_preserves_diagnostic_precision_and_rejects_loss);
    RUN_TEST(test_ratio_journal_rejects_legacy_corrupt_or_unreadable_records);
    RUN_TEST(test_ratio_journal_failed_write_does_not_apply_or_retry);
    RUN_TEST(test_ratio_reading_compensates_proportional_changes_only);
    RUN_TEST(test_ratio_reference_limits_and_pair_skew_boundaries);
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
