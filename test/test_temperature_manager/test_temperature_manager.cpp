#ifdef ARDUINO
#include <Arduino.h>
#endif
#include <unity.h>
#include <cstring>
#include "sensor_config.h"
#include "temperature_sensor_startup.h"

using namespace BoatEngine;

#ifndef ARDUINO
void setUp() {
}

void tearDown() {
}
#endif

void test_temperature_read_configuration(void) {
    TEST_ASSERT_EQUAL(25, BoatSensorConfig::ONEWIRE_PIN);
    TEST_ASSERT_EQUAL(2000, BoatSensorConfig::TEMPERATURE_READ_DELAY_MS);
}

// Test coolant temperature sensor configuration
void test_coolant_sensor_definition(void) {
    const BoatSensorConfig::TemperatureSensorDef& sensor = BoatSensorConfig::COOLANT_TEMP;
    
    TEST_ASSERT_NOT_NULL(sensor.base_name);
    TEST_ASSERT_NOT_NULL(sensor.human_label);
    TEST_ASSERT_NOT_NULL(sensor.signal_k_path);
    
    TEST_ASSERT_EQUAL_STRING("coolantTemperature", sensor.base_name);
    TEST_ASSERT_EQUAL_STRING("Coolant Temperature", sensor.human_label);
    TEST_ASSERT_EQUAL_STRING("propulsion.main.coolantTemperature", sensor.signal_k_path);
}

// Test seawater inlet temperature sensor configuration
void test_seawater_in_sensor_definition(void) {
    const BoatSensorConfig::TemperatureSensorDef& sensor = BoatSensorConfig::SEAWATER_IN_TEMP;
    
    TEST_ASSERT_NOT_NULL(sensor.base_name);
    TEST_ASSERT_NOT_NULL(sensor.human_label);
    TEST_ASSERT_NOT_NULL(sensor.signal_k_path);
    
    TEST_ASSERT_EQUAL_STRING("seaWaterInTemperature", sensor.base_name);
    TEST_ASSERT_EQUAL_STRING("Sea Water In Temperature", sensor.human_label);
    TEST_ASSERT_EQUAL_STRING("propulsion.main.seaWaterInTemperature", sensor.signal_k_path);
}

// Test seawater outlet temperature sensor configuration
void test_seawater_out_sensor_definition(void) {
    const BoatSensorConfig::TemperatureSensorDef& sensor = BoatSensorConfig::SEAWATER_OUT_TEMP;
    
    TEST_ASSERT_NOT_NULL(sensor.base_name);
    TEST_ASSERT_NOT_NULL(sensor.human_label);
    TEST_ASSERT_NOT_NULL(sensor.signal_k_path);
    
    TEST_ASSERT_EQUAL_STRING("seaWaterOutTemperature", sensor.base_name);
    TEST_ASSERT_EQUAL_STRING("Sea Water Out Temperature", sensor.human_label);
    TEST_ASSERT_EQUAL_STRING("propulsion.main.seaWaterOutTemperature", sensor.signal_k_path);
}

void test_engine_room_sensor_definition(void) {
    const BoatSensorConfig::TemperatureSensorDef& sensor = BoatSensorConfig::ENGINE_ROOM_TEMP;
    TEST_ASSERT_EQUAL_STRING("engineRoomTemperature", sensor.base_name);
    TEST_ASSERT_EQUAL_STRING("Engine Room Temperature", sensor.human_label);
    TEST_ASSERT_EQUAL_STRING("environment.inside.engineRoom.temperature", sensor.signal_k_path);
}

void test_engine_room_configuration_is_distinct(void) {
    const auto& room = BoatSensorConfig::ENGINE_ROOM_TEMP;
    const BoatSensorConfig::TemperatureSensorDef* existing[] = {
        &BoatSensorConfig::COOLANT_TEMP,
        &BoatSensorConfig::SEAWATER_IN_TEMP,
        &BoatSensorConfig::SEAWATER_OUT_TEMP,
    };
    const int room_orders[] = {room.sensor_sort_order, room.linear_sort_order, room.sk_sort_order};
    const int other_orders[] = {
        BoatSensorConfig::RPM_CONFIG_SORT_ORDER,
        BoatSensorConfig::RPM_SK_PATH_SORT_ORDER,
        BoatSensorConfig::ENGINE_HOURS_CONFIG_SORT_ORDER,
        BoatSensorConfig::ENGINE_HOURS_SK_SORT_ORDER,
        BoatSensorConfig::ENGINE_SHUTDOWN_SORT_ORDER,
    };

    for (const auto* sensor : existing) {
        TEST_ASSERT_NOT_EQUAL(0, std::strcmp(room.base_name, sensor->base_name));
        TEST_ASSERT_NOT_EQUAL(0, std::strcmp(room.signal_k_path, sensor->signal_k_path));
        const int sensor_orders[] = {
            sensor->sensor_sort_order, sensor->linear_sort_order, sensor->sk_sort_order
        };
        for (int room_order : room_orders) {
            for (int sensor_order : sensor_orders) {
                TEST_ASSERT_NOT_EQUAL(room_order, sensor_order);
            }
        }
    }

    for (int i = 0; i < 3; ++i) {
        for (int j = i + 1; j < 3; ++j) {
            TEST_ASSERT_NOT_EQUAL(room_orders[i], room_orders[j]);
        }
        for (int other_order : other_orders) {
            TEST_ASSERT_NOT_EQUAL(room_orders[i], other_order);
        }
    }
}

// Test temperature sensor sort orders are defined
void test_temperature_sort_orders(void) {
    // Sort orders should be valid integers
    TEST_ASSERT_GREATER_OR_EQUAL(0, BoatSensorConfig::COOLANT_TEMP.sensor_sort_order);
    TEST_ASSERT_GREATER_OR_EQUAL(0, BoatSensorConfig::SEAWATER_IN_TEMP.sensor_sort_order);
    TEST_ASSERT_GREATER_OR_EQUAL(0, BoatSensorConfig::SEAWATER_OUT_TEMP.sensor_sort_order);
}

// Test temperature sensor sort orders are unique
void test_temperature_sort_orders_unique(void) {
    TEST_ASSERT_NOT_EQUAL(BoatSensorConfig::COOLANT_TEMP.sensor_sort_order,
                          BoatSensorConfig::SEAWATER_IN_TEMP.sensor_sort_order);
    TEST_ASSERT_NOT_EQUAL(BoatSensorConfig::COOLANT_TEMP.sensor_sort_order,
                          BoatSensorConfig::SEAWATER_OUT_TEMP.sensor_sort_order);
    TEST_ASSERT_NOT_EQUAL(BoatSensorConfig::SEAWATER_IN_TEMP.sensor_sort_order,
                          BoatSensorConfig::SEAWATER_OUT_TEMP.sensor_sort_order);
}

// Test temperature sensor Signal K paths are different
void test_temperature_sk_paths_unique(void) {
    TEST_ASSERT_NOT_EQUAL(
        strcmp(BoatSensorConfig::COOLANT_TEMP.signal_k_path, 
               BoatSensorConfig::SEAWATER_IN_TEMP.signal_k_path), 
        0);
    TEST_ASSERT_NOT_EQUAL(
        strcmp(BoatSensorConfig::COOLANT_TEMP.signal_k_path, 
               BoatSensorConfig::SEAWATER_OUT_TEMP.signal_k_path), 
        0);
    TEST_ASSERT_NOT_EQUAL(
        strcmp(BoatSensorConfig::SEAWATER_IN_TEMP.signal_k_path, 
               BoatSensorConfig::SEAWATER_OUT_TEMP.signal_k_path), 
        0);
}

// Test temperature configuration values are reasonable
void test_temperature_configuration_validity(void) {
    // Pin should be a valid GPIO pin (0-39 for ESP32)
    TEST_ASSERT_GREATER_OR_EQUAL(0, BoatSensorConfig::ONEWIRE_PIN);
    TEST_ASSERT_LESS_THAN(40, BoatSensorConfig::ONEWIRE_PIN);
    
    // Read delay should be at least 750ms (DS18B20 conversion takes time)
    TEST_ASSERT_GREATER_OR_EQUAL(750, BoatSensorConfig::TEMPERATURE_READ_DELAY_MS);
    TEST_ASSERT_LESS_THAN(10000, BoatSensorConfig::TEMPERATURE_READ_DELAY_MS);
}

void test_saved_sensor_address_classification(void) {
    TEST_ASSERT_EQUAL(static_cast<int>(TemperatureAddressState::Configured),
                      static_cast<int>(classifyTemperatureAddress("28:01:aB:cd:00:00:00:01")));
    TEST_ASSERT_EQUAL(static_cast<int>(TemperatureAddressState::Unconfigured),
                      static_cast<int>(classifyTemperatureAddress("00:00:00:00:00:00:00:00")));
    TEST_ASSERT_EQUAL(static_cast<int>(TemperatureAddressState::Invalid),
                      static_cast<int>(classifyTemperatureAddress(nullptr)));
    TEST_ASSERT_EQUAL(static_cast<int>(TemperatureAddressState::Invalid),
                      static_cast<int>(classifyTemperatureAddress("28:01:00")));
    TEST_ASSERT_EQUAL(static_cast<int>(TemperatureAddressState::Invalid),
                      static_cast<int>(classifyTemperatureAddress("28:01:xx:00:00:00:00:01")));
}

void test_saved_addresses_are_initialized_before_automatic_assignments(void) {
    const std::vector<TemperatureAddressState> states = {
        TemperatureAddressState::Unconfigured,
        TemperatureAddressState::Configured,
        TemperatureAddressState::Invalid,
        TemperatureAddressState::Configured
    };
    const auto order = temperatureSensorStartupOrder(states);
    TEST_ASSERT_EQUAL_UINT(3, order.size());
    TEST_ASSERT_EQUAL_UINT(1, order[0]);
    TEST_ASSERT_EQUAL_UINT(3, order[1]);
    TEST_ASSERT_EQUAL_UINT(0, order[2]);
}

int runTests() {
    UNITY_BEGIN();
    
    RUN_TEST(test_temperature_read_configuration);
    RUN_TEST(test_coolant_sensor_definition);
    RUN_TEST(test_seawater_in_sensor_definition);
    RUN_TEST(test_seawater_out_sensor_definition);
    RUN_TEST(test_engine_room_sensor_definition);
    RUN_TEST(test_engine_room_configuration_is_distinct);
    RUN_TEST(test_temperature_sort_orders);
    RUN_TEST(test_temperature_sort_orders_unique);
    RUN_TEST(test_temperature_sk_paths_unique);
    RUN_TEST(test_temperature_configuration_validity);
    RUN_TEST(test_saved_sensor_address_classification);
    RUN_TEST(test_saved_addresses_are_initialized_before_automatic_assignments);
    
    return UNITY_END();
}

#ifdef ARDUINO
void setup() {
    delay(2000);
    runTests();
}

void loop() {
    // Nothing to do here
}
#else
int main(int, char**) {
    return runTests();
}
#endif
