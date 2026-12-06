#include "sender_calibration_settings.h"

#include <algorithm>
#include <cstdio>
#include <limits>

namespace BoatEngine {

namespace {
constexpr size_t kDefaultFormPoints = 6;
constexpr float kPascalsPerPsi = 6894.757293168f;
constexpr float kKelvinOffset = 273.15f;

void pointKey(char* key, size_t size, const char* prefix, size_t index) {
    std::snprintf(key, size, "%s%u", prefix, static_cast<unsigned int>(index + 1));
}
}

bool senderCalibrationFromJson(const JsonObjectConst& json, SenderCalibration& calibration) {
    if (!json["samples"].is<JsonArrayConst>()) {
        return false;
    }

    const JsonArrayConst samples = json["samples"].as<JsonArrayConst>();
    if (samples.size() > SenderCalibration::MAX_POINTS) {
        return false;
    }

    std::vector<SenderCalibrationPoint> points;
    points.reserve(samples.size());
    for (JsonVariantConst entry : samples) {
        if (!entry.is<JsonObjectConst>() ||
            !entry["input"].is<float>() || !entry["output"].is<float>()) {
            return false;
        }
        points.push_back({entry["input"].as<float>(), entry["output"].as<float>()});
    }
    return calibration.setPoints(points);
}

bool senderCalibrationToJson(JsonObject& json, const SenderCalibration& calibration) {
    JsonArray samples = json["samples"].to<JsonArray>();
    if (samples.isNull()) {
        return false;
    }
    for (const auto& point : calibration.points()) {
        JsonObject entry = samples.add<JsonObject>();
        if (entry.isNull()) {
            return false;
        }
        entry["input"] = point.voltage;
        entry["output"] = point.value;
    }
    return true;
}

bool senderCalibrationFormToJson(const JsonObjectConst& form, JsonObject& json, bool pressure) {
    if (!form["pointCount"].is<unsigned int>()) {
        return false;
    }
    const unsigned int count = form["pointCount"].as<unsigned int>();
    if (count > SenderCalibration::MAX_POINTS) {
        return false;
    }
    JsonArray samples = json["samples"].to<JsonArray>();
    if (samples.isNull()) {
        return false;
    }
    for (unsigned int i = 0; i < count; ++i) {
        char input[16];
        char output[16];
        pointKey(input, sizeof(input), "input", i);
        pointKey(output, sizeof(output), "output", i);
        if (!form[input].is<float>() || !form[output].is<float>()) {
            return false;
        }
        JsonObject sample = samples.add<JsonObject>();
        if (sample.isNull()) {
            return false;
        }
        sample["input"] = form[input].as<float>();
        const float value = form[output].as<float>();
        sample["output"] = pressure ? value * kPascalsPerPsi : value + kKelvinOffset;
    }
    return true;
}

bool senderCalibrationToForm(JsonObject& form, const SenderCalibration& calibration, bool pressure) {
    const auto& points = calibration.points();
    form["pointCount"] = points.size();
    const size_t fields = std::max(kDefaultFormPoints, points.size());
    for (size_t i = 0; i < fields; ++i) {
        char input[16];
        char output[16];
        pointKey(input, sizeof(input), "input", i);
        pointKey(output, sizeof(output), "output", i);
        form[input] = i < points.size() ? points[i].voltage : 0.0f;
        form[output] = i < points.size()
            ? (pressure ? points[i].value / kPascalsPerPsi : points[i].value - kKelvinOffset)
            : 0.0f;
    }
    return true;
}

namespace {

bool calibrationFormSchema(JsonObject& schema, bool pressure, size_t point_count, bool ratio) {
    if (point_count > SenderCalibration::MAX_POINTS) {
        return false;
    }
    const size_t fields = std::max(kDefaultFormPoints, point_count);
    schema["type"] = "object";
    JsonObject properties = schema["properties"].to<JsonObject>();
    if (ratio) {
        JsonObject status = properties["storageStatus"].to<JsonObject>();
        status["type"] = "string";
        status["title"] = "Calibration storage";
        status["readOnly"] = true;
    }
    JsonObject count = properties["pointCount"].to<JsonObject>();
    count["type"] = "integer";
    count["title"] = "Number of points (0 to clear)";
    count["minimum"] = 0;
    count["maximum"] = fields;
    for (size_t i = 0; i < fields; ++i) {
        char input[16];
        char output[16];
        char input_title[48];
        char output_title[40];
        pointKey(input, sizeof(input), "input", i);
        pointKey(output, sizeof(output), "output", i);
        std::snprintf(input_title, sizeof(input_title), "Point %u - %sADC voltage (V)",
                      static_cast<unsigned int>(i + 1), ratio ? "sender " : "");
        std::snprintf(output_title, sizeof(output_title), "Point %u - %s",
                      static_cast<unsigned int>(i + 1),
                      pressure ? "pressure (psi)" : "temperature (degrees C)");
        JsonObject input_schema = properties[input].to<JsonObject>();
        input_schema["type"] = "number";
        input_schema["title"] = input_title;
        input_schema["minimum"] = 0;
        if (ratio) {
            char reference[16];
            char reference_title[48];
            pointKey(reference, sizeof(reference), "reference", i);
            std::snprintf(reference_title, sizeof(reference_title), "Point %u - A2 ADC voltage (V)",
                          static_cast<unsigned int>(i + 1));
            JsonObject reference_schema = properties[reference].to<JsonObject>();
            reference_schema["type"] = "number";
            reference_schema["title"] = reference_title;
            reference_schema["minimum"] = 0;
        }
        JsonObject output_schema = properties[output].to<JsonObject>();
        output_schema["type"] = "number";
        output_schema["title"] = output_title;
        output_schema["minimum"] = pressure ? 0.0f : -kKelvinOffset;
    }
    return !properties.isNull();
}

} // namespace

bool senderCalibrationFormSchema(JsonObject& schema, bool pressure, size_t point_count) {
    return calibrationFormSchema(schema, pressure, point_count, false);
}

bool senderRatioCalibrationFromJson(const JsonObjectConst& json, SenderRatioCalibration& calibration) {
    if (!json["version"].is<unsigned int>() || json["version"].as<unsigned int>() != 1 ||
        !json["samples"].is<JsonArrayConst>()) {
        return false;
    }
    const JsonArrayConst samples = json["samples"].as<JsonArrayConst>();
    if (samples.size() > SenderCalibration::MAX_POINTS) {
        return false;
    }
    std::vector<SenderRatioCalibrationPoint> points;
    points.reserve(samples.size());
    for (JsonVariantConst entry : samples) {
        if (!entry.is<JsonObjectConst>() || !entry["input"].is<float>() ||
            !entry["reference"].is<float>() || !entry["output"].is<float>()) {
            return false;
        }
        points.push_back({entry["input"].as<float>(), entry["reference"].as<float>(),
                          entry["output"].as<float>()});
    }
    return calibration.setPoints(points);
}

bool senderRatioCalibrationToJson(JsonObject& json, const SenderRatioCalibration& calibration) {
    json["version"] = 1;
    JsonArray samples = json["samples"].to<JsonArray>();
    if (samples.isNull()) {
        return false;
    }
    for (const auto& point : calibration.points()) {
        JsonObject entry = samples.add<JsonObject>();
        if (entry.isNull()) {
            return false;
        }
        entry["input"] = point.sender_voltage;
        entry["reference"] = point.reference_voltage;
        entry["output"] = point.value;
    }
    return true;
}

bool senderRatioCalibrationFormToJson(const JsonObjectConst& form, JsonObject& json, bool pressure) {
    if (!senderCalibrationFormToJson(form, json, pressure)) {
        return false;
    }
    json["version"] = 1;
    JsonArray samples = json["samples"].as<JsonArray>();
    for (size_t i = 0; i < samples.size(); ++i) {
        char reference[16];
        pointKey(reference, sizeof(reference), "reference", i);
        if (!form[reference].is<float>()) {
            return false;
        }
        samples[i]["reference"] = form[reference].as<float>();
    }
    return true;
}

bool senderRatioCalibrationToForm(JsonObject& form, const SenderRatioCalibration& calibration, bool pressure) {
    const auto& points = calibration.points();
    form["pointCount"] = points.size();
    const size_t fields = std::max(kDefaultFormPoints, points.size());
    for (size_t i = 0; i < fields; ++i) {
        char input[16];
        char reference[16];
        char output[16];
        pointKey(input, sizeof(input), "input", i);
        pointKey(reference, sizeof(reference), "reference", i);
        pointKey(output, sizeof(output), "output", i);
        form[input] = i < points.size() ? points[i].sender_voltage : 0.0f;
        form[reference] = i < points.size() ? points[i].reference_voltage : 0.0f;
        form[output] = i < points.size()
            ? (pressure ? points[i].value / kPascalsPerPsi : points[i].value - kKelvinOffset)
            : 0.0f;
    }
    return true;
}

bool senderRatioCalibrationFormSchema(JsonObject& schema, bool pressure, size_t point_count) {
    return calibrationFormSchema(schema, pressure, point_count, true);
}

namespace {

template <typename Calibration>
SenderCalibrationLoadResult loadJournal(
    SenderCalibrationSlots& slots, int& active_slot, uint64_t& current_generation,
    Calibration& calibration, bool (*fromJson)(const JsonObjectConst&, Calibration&), bool strict) {
    bool invalid = false;
    bool found = false;
    Calibration latest;
    uint64_t latest_generation = 0;
    int latest_slot = -1;

    for (int slot = 0; slot < 2; ++slot) {
        std::string content;
        const auto status = slots.read(slot, content);
        if (status == SenderCalibrationSlotRead::Missing) {
            continue;
        }
        JsonDocument json;
        Calibration candidate;
        if (status == SenderCalibrationSlotRead::Error ||
            deserializeJson(json, content) ||
            !json["generation"].is<uint64_t>() ||
            json["generation"].as<uint64_t>() == 0 ||
            !fromJson(json.as<JsonObjectConst>(), candidate)) {
            invalid = true;
            continue;
        }
        const uint64_t generation = json["generation"].as<uint64_t>();
        if (strict && found && generation == latest_generation) {
            invalid = true;
        }
        if (!found || generation > latest_generation) {
            latest = candidate;
            latest_generation = generation;
            latest_slot = slot;
            found = true;
        }
    }

    if (strict && invalid) {
        calibration = Calibration();
        active_slot = -1;
        current_generation = 0;
        return SenderCalibrationLoadResult::Error;
    }
    calibration = latest;
    active_slot = latest_slot;
    current_generation = latest_generation;
    if (!found) {
        return invalid ? SenderCalibrationLoadResult::Error
                       : SenderCalibrationLoadResult::Empty;
    }
    return invalid ? SenderCalibrationLoadResult::Recovered
                   : SenderCalibrationLoadResult::Loaded;
}

template <typename Calibration>
bool storeJournal(SenderCalibrationSlots& slots, int& active_slot, uint64_t& generation,
                  const Calibration& calibration, bool (*toJson)(JsonObject&, const Calibration&),
                  bool (*validate)(const Calibration&, const std::string&) = nullptr) {
    if (generation == std::numeric_limits<uint64_t>::max()) {
        return false;
    }
    JsonDocument json;
    JsonObject object = json.to<JsonObject>();
    object["generation"] = generation + 1;
    if (!toJson(object, calibration) || json.overflowed()) {
        return false;
    }
    std::string expected;
    if (serializeJson(json, expected) == 0 || (validate && !validate(calibration, expected))) {
        return false;
    }
    const int next_slot = active_slot == 0 ? 1 : 0;
    if (!slots.write(next_slot, expected)) {
        return false;
    }
    std::string actual;
    if (slots.read(next_slot, actual) != SenderCalibrationSlotRead::Found ||
        actual != expected) {
        return false;
    }
    ++generation;
    active_slot = next_slot;
    return true;
}

bool validateRatioSerialization(const SenderRatioCalibration& calibration, const std::string& content) {
    JsonDocument document;
    SenderRatioCalibration restored;
    if (deserializeJson(document, content) ||
        !senderRatioCalibrationFromJson(document.as<JsonObjectConst>(), restored) ||
        restored.points().size() != calibration.points().size()) {
        return false;
    }
    for (size_t i = 0; i < calibration.points().size(); ++i) {
        const auto& original = calibration.points()[i];
        const auto& saved = restored.points()[i];
        if (original.sender_voltage != saved.sender_voltage ||
            original.reference_voltage != saved.reference_voltage) {
            return false;
        }
    }
    return true;
}

bool normalizeRatioCalibration(const SenderRatioCalibration& calibration,
                               SenderRatioCalibration& normalized) {
    JsonDocument document;
    JsonObject object = document.to<JsonObject>();
    std::string content;
    if (!senderRatioCalibrationToJson(object, calibration) || document.overflowed() ||
        serializeJson(document, content) == 0 || !validateRatioSerialization(calibration, content)) {
        return false;
    }
    document.clear();
    return !deserializeJson(document, content) &&
           senderRatioCalibrationFromJson(document.as<JsonObjectConst>(), normalized);
}

} // namespace

SenderCalibrationLoadResult SenderCalibrationJournal::load(SenderCalibration& calibration) {
    return loadJournal(slots_, active_slot_, generation_, calibration, senderCalibrationFromJson, false);
}

bool SenderCalibrationJournal::store(const SenderCalibration& calibration) {
    return storeJournal(slots_, active_slot_, generation_, calibration, senderCalibrationToJson);
}

SenderCalibrationLoadResult SenderRatioCalibrationJournal::load(SenderRatioCalibration& calibration) {
    const auto result = loadJournal(
        slots_, active_slot_, generation_, calibration, senderRatioCalibrationFromJson, true);
    ready_ = result == SenderCalibrationLoadResult::Loaded || result == SenderCalibrationLoadResult::Empty;
    return result;
}

bool SenderRatioCalibrationJournal::store(const SenderRatioCalibration& calibration) {
    if (!ready_ || !storeJournal(slots_, active_slot_, generation_, calibration,
                                 senderRatioCalibrationToJson, validateRatioSerialization)) {
        ready_ = false;
        return false;
    }
    return true;
}

SenderCalibrationUpdateResult updateSenderCalibration(
    const JsonObjectConst& json, SenderCalibration& calibration, SenderCalibrationStore& store) {
    SenderCalibration candidate;
    if (!senderCalibrationFromJson(json, candidate)) {
        return SenderCalibrationUpdateResult::Invalid;
    }
    if (!store.store(candidate)) {
        return SenderCalibrationUpdateResult::StorageError;
    }
    calibration = candidate;
    return SenderCalibrationUpdateResult::Applied;
}

SenderCalibrationUpdateResult updateSenderRatioCalibration(
    const JsonObjectConst& json, SenderRatioCalibration& calibration, SenderRatioCalibrationJournal& store) {
    SenderRatioCalibration candidate;
    if (!senderRatioCalibrationFromJson(json, candidate)) {
        return SenderCalibrationUpdateResult::Invalid;
    }
    SenderRatioCalibration normalized;
    if (!normalizeRatioCalibration(candidate, normalized)) {
        return SenderCalibrationUpdateResult::Invalid;
    }
    if (!store.store(normalized)) {
        return SenderCalibrationUpdateResult::StorageError;
    }
    calibration = normalized;
    return SenderCalibrationUpdateResult::Applied;
}

} // namespace BoatEngine
