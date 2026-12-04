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

bool senderCalibrationFormSchema(JsonObject& schema, bool pressure, size_t point_count) {
    if (point_count > SenderCalibration::MAX_POINTS) {
        return false;
    }
    const size_t fields = std::max(kDefaultFormPoints, point_count);
    schema["type"] = "object";
    JsonObject properties = schema["properties"].to<JsonObject>();
    JsonObject count = properties["pointCount"].to<JsonObject>();
    count["type"] = "integer";
    count["title"] = "Number of points (0 to clear)";
    count["minimum"] = 0;
    count["maximum"] = fields;
    for (size_t i = 0; i < fields; ++i) {
        char input[16];
        char output[16];
        char input_title[32];
        char output_title[40];
        pointKey(input, sizeof(input), "input", i);
        pointKey(output, sizeof(output), "output", i);
        std::snprintf(input_title, sizeof(input_title), "Point %u - ADC voltage (V)",
                      static_cast<unsigned int>(i + 1));
        std::snprintf(output_title, sizeof(output_title), "Point %u - %s",
                      static_cast<unsigned int>(i + 1),
                      pressure ? "pressure (psi)" : "temperature (degrees C)");
        JsonObject input_schema = properties[input].to<JsonObject>();
        input_schema["type"] = "number";
        input_schema["title"] = input_title;
        input_schema["minimum"] = 0;
        JsonObject output_schema = properties[output].to<JsonObject>();
        output_schema["type"] = "number";
        output_schema["title"] = output_title;
        output_schema["minimum"] = pressure ? 0.0f : -kKelvinOffset;
    }
    return !properties.isNull();
}

SenderCalibrationLoadResult SenderCalibrationJournal::load(SenderCalibration& calibration) {
    bool invalid = false;
    bool found = false;
    SenderCalibration latest;
    uint64_t latest_generation = 0;
    int latest_slot = -1;

    for (int slot = 0; slot < 2; ++slot) {
        std::string content;
        const auto status = slots_.read(slot, content);
        if (status == SenderCalibrationSlotRead::Missing) {
            continue;
        }
        JsonDocument json;
        SenderCalibration candidate;
        if (status == SenderCalibrationSlotRead::Error ||
            deserializeJson(json, content) ||
            !json["generation"].is<uint64_t>() ||
            json["generation"].as<uint64_t>() == 0 ||
            !senderCalibrationFromJson(json.as<JsonObjectConst>(), candidate)) {
            invalid = true;
            continue;
        }
        const uint64_t generation = json["generation"].as<uint64_t>();
        if (!found || generation > latest_generation) {
            latest = candidate;
            latest_generation = generation;
            latest_slot = slot;
            found = true;
        }
    }

    calibration = latest;
    active_slot_ = latest_slot;
    generation_ = latest_generation;
    if (!found) {
        return invalid ? SenderCalibrationLoadResult::Error
                       : SenderCalibrationLoadResult::Empty;
    }
    return invalid ? SenderCalibrationLoadResult::Recovered
                   : SenderCalibrationLoadResult::Loaded;
}

bool SenderCalibrationJournal::store(const SenderCalibration& calibration) {
    if (generation_ == std::numeric_limits<uint64_t>::max()) {
        return false;
    }
    JsonDocument json;
    JsonObject object = json.to<JsonObject>();
    object["generation"] = generation_ + 1;
    if (!senderCalibrationToJson(object, calibration) || json.overflowed()) {
        return false;
    }
    std::string expected;
    if (serializeJson(json, expected) == 0) {
        return false;
    }
    const int next_slot = active_slot_ == 0 ? 1 : 0;
    if (!slots_.write(next_slot, expected)) {
        return false;
    }
    std::string actual;
    if (slots_.read(next_slot, actual) != SenderCalibrationSlotRead::Found ||
        actual != expected) {
        return false;
    }
    ++generation_;
    active_slot_ = next_slot;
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

} // namespace BoatEngine
