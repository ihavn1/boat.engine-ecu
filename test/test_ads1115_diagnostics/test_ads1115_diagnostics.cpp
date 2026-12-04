#include <unity.h>

#ifdef ARDUINO
#include <Arduino.h>
#endif

#include "ads1115_diagnostics.h"

using namespace BoatEngine;

void setUp() {}
void tearDown() {}

class FakeBus : public Ads1115Bus {
public:
    bool begin() override {
        ++begins;
        return begin_ok;
    }

    bool writeRegister(uint8_t address, uint8_t reg, uint16_t value) override {
        ++writes;
        last_address = address;
        last_register = reg;
        config = value;
        return write_ok;
    }

    bool readRegister(uint8_t address, uint8_t reg, uint16_t& value) override {
        ++reads;
        last_address = address;
        if (!read_ok) {
            return false;
        }
        value = reg == 1 ? config_read : conversion;
        return true;
    }

    bool begin_ok = true;
    bool write_ok = true;
    bool read_ok = true;
    int begins = 0;
    int writes = 0;
    int reads = 0;
    uint8_t last_address = 0;
    uint8_t last_register = 0;
    uint16_t config = 0;
    uint16_t config_read = 0;
    uint16_t conversion = 0;
};

void test_disabled_does_not_touch_bus() {
    FakeBus bus;
    Ads1115Diagnostics diagnostics(bus);
    diagnostics.tick(0);
    diagnostics.tick(10000);
    TEST_ASSERT_EQUAL(0, bus.begins);
    TEST_ASSERT_EQUAL(0, bus.writes);
    TEST_ASSERT_EQUAL(static_cast<int>(Ads1115Status::Disabled),
                      static_cast<int>(diagnostics.status()));
    TEST_ASSERT_EQUAL(static_cast<int>(Ads1115SampleStatus::Unavailable),
                      static_cast<int>(diagnostics.sample(0, 10000).status));
}

void test_samples_channels_and_expires_stale_values() {
    FakeBus bus;
    Ads1115Diagnostics diagnostics(bus);
    diagnostics.configure(true, 0x49);
    diagnostics.tick(100);
    TEST_ASSERT_EQUAL(1, bus.begins);
    TEST_ASSERT_EQUAL_HEX8(0x49, bus.last_address);
    TEST_ASSERT_EQUAL_HEX8(1, bus.last_register);
    TEST_ASSERT_EQUAL_HEX16(0xc383, bus.config);
    bus.config_read = bus.config;
    bus.conversion = 8000;
    diagnostics.tick(200);
    TEST_ASSERT_EQUAL(static_cast<int>(Ads1115SampleStatus::Valid),
                      static_cast<int>(diagnostics.sample(0, 200).status));
    TEST_ASSERT_EQUAL(8000, diagnostics.sample(0, 200).raw);
    TEST_ASSERT_EQUAL(static_cast<int>(Ads1115SampleStatus::Unavailable),
                      static_cast<int>(diagnostics.sample(1, 200).status));

    diagnostics.tick(300);
    TEST_ASSERT_EQUAL_HEX16(0xd383, bus.config);
    bus.config_read = bus.config;
    bus.conversion = 16000;
    diagnostics.tick(400);
    TEST_ASSERT_EQUAL(16000, diagnostics.sample(1, 400).raw);
    diagnostics.tick(500);
    TEST_ASSERT_EQUAL_HEX16(0xf383, bus.config);
    bus.config_read = bus.config;
    bus.conversion = 12000;
    diagnostics.tick(600);
    TEST_ASSERT_EQUAL(12000, diagnostics.sample(3, 600).raw);
    TEST_ASSERT_EQUAL(static_cast<int>(Ads1115SampleStatus::Unavailable),
                      static_cast<int>(diagnostics.sample(2, 600).status));
    diagnostics.tick(700);
    TEST_ASSERT_EQUAL_HEX16(0xc383, bus.config);
    TEST_ASSERT_EQUAL(static_cast<int>(Ads1115Status::Sampling),
                      static_cast<int>(diagnostics.status()));
    TEST_ASSERT_EQUAL(static_cast<int>(Ads1115SampleStatus::Unavailable),
                      static_cast<int>(diagnostics.sample(0, 2200).status));
    diagnostics.configure(false, 0x49);
    const int writes = bus.writes;
    diagnostics.tick(5000);
    TEST_ASSERT_EQUAL(writes, bus.writes);
    TEST_ASSERT_EQUAL(static_cast<int>(Ads1115SampleStatus::Unavailable),
                      static_cast<int>(diagnostics.sample(1, 5000).status));
    TEST_ASSERT_EQUAL(static_cast<int>(Ads1115SampleStatus::Unavailable),
                      static_cast<int>(diagnostics.sample(3, 5000).status));
}

void test_bus_failure_invalidates_and_retries() {
    FakeBus bus;
    Ads1115Diagnostics diagnostics(bus);
    diagnostics.configure(true, 0x48);
    diagnostics.tick(0);
    bus.config_read = bus.config;
    bus.conversion = 8000;
    diagnostics.tick(100);
    bus.write_ok = false;
    diagnostics.tick(200);
    TEST_ASSERT_EQUAL(static_cast<int>(Ads1115Status::BusError),
                      static_cast<int>(diagnostics.status()));
    TEST_ASSERT_EQUAL(static_cast<int>(Ads1115SampleStatus::Unavailable),
                      static_cast<int>(diagnostics.sample(0, 200).status));
    const int writes = bus.writes;
    diagnostics.tick(1199);
    TEST_ASSERT_EQUAL(writes, bus.writes);
    bus.write_ok = true;
    diagnostics.tick(1200);
    TEST_ASSERT_EQUAL(writes + 1, bus.writes);
}

void test_timeout_and_unexpected_configuration_are_reported() {
    FakeBus bus;
    Ads1115Diagnostics diagnostics(bus);
    diagnostics.configure(true, 0x48);
    diagnostics.tick(0);
    bus.config_read = bus.config & 0x7fff;
    diagnostics.tick(100);
    TEST_ASSERT_EQUAL(static_cast<int>(Ads1115Status::Starting),
                      static_cast<int>(diagnostics.status()));
    diagnostics.tick(300);
    TEST_ASSERT_EQUAL(static_cast<int>(Ads1115Status::ConversionTimeout),
                      static_cast<int>(diagnostics.status()));
    diagnostics.tick(1300);
    bus.config_read = 0xffff;
    diagnostics.tick(1400);
    TEST_ASSERT_EQUAL(static_cast<int>(Ads1115Status::UnexpectedConfig),
                      static_cast<int>(diagnostics.status()));
}

void test_negative_and_saturated_codes_are_invalid() {
    FakeBus bus;
    Ads1115Diagnostics diagnostics(bus);
    diagnostics.configure(true, 0x48);
    diagnostics.tick(0);
    bus.config_read = bus.config;
    bus.conversion = 0xffff;
    diagnostics.tick(100);
    TEST_ASSERT_EQUAL(static_cast<int>(Ads1115SampleStatus::Invalid),
                      static_cast<int>(diagnostics.sample(0, 100).status));
    diagnostics.tick(200);
    bus.config_read = bus.config;
    bus.conversion = 0x7fff;
    diagnostics.tick(300);
    TEST_ASSERT_EQUAL(static_cast<int>(Ads1115SampleStatus::Invalid),
                      static_cast<int>(diagnostics.sample(1, 300).status));
}

void test_read_failure_and_address_change_clear_old_samples() {
    FakeBus bus;
    Ads1115Diagnostics diagnostics(bus);
    diagnostics.configure(true, 0x48);
    diagnostics.tick(0);
    bus.config_read = bus.config;
    bus.conversion = 100;
    diagnostics.tick(100);
    diagnostics.configure(true, 0x4b);
    TEST_ASSERT_EQUAL(static_cast<int>(Ads1115SampleStatus::Unavailable),
                      static_cast<int>(diagnostics.sample(0, 100).status));
    diagnostics.tick(200);
    TEST_ASSERT_EQUAL_HEX8(0x4b, bus.last_address);
    bus.read_ok = false;
    diagnostics.tick(300);
    TEST_ASSERT_EQUAL(static_cast<int>(Ads1115Status::BusError),
                      static_cast<int>(diagnostics.status()));
}

void test_failed_bus_initialization_retries() {
    FakeBus bus;
    bus.begin_ok = false;
    Ads1115Diagnostics diagnostics(bus);
    diagnostics.configure(true, 0x48);
    diagnostics.tick(0);
    TEST_ASSERT_EQUAL(static_cast<int>(Ads1115Status::BusError),
                      static_cast<int>(diagnostics.status()));
    TEST_ASSERT_EQUAL(0, bus.writes);
    diagnostics.tick(999);
    TEST_ASSERT_EQUAL(1, bus.begins);
    bus.begin_ok = true;
    diagnostics.tick(1000);
    TEST_ASSERT_EQUAL(2, bus.begins);
    TEST_ASSERT_EQUAL(1, bus.writes);
}

void test_a3_invalid_stale_and_bus_failure_are_unavailable() {
    FakeBus bus;
    Ads1115Diagnostics diagnostics(bus);
    diagnostics.configure(true, 0x48);
    for (uint32_t t = 0; t < 600; t += 200) {
        diagnostics.tick(t);
        bus.config_read = bus.config;
        bus.conversion = t == 400 ? 0x7fff : 8000;
        diagnostics.tick(t + 100);
    }
    TEST_ASSERT_EQUAL(static_cast<int>(Ads1115SampleStatus::Invalid),
                      static_cast<int>(diagnostics.sample(3, 500).status));
    for (uint32_t t = 600; t < 1200; t += 200) {
        diagnostics.tick(t);
        bus.config_read = bus.config;
        bus.conversion = 8000;
        diagnostics.tick(t + 100);
    }
    TEST_ASSERT_EQUAL(static_cast<int>(Ads1115SampleStatus::Valid),
                      static_cast<int>(diagnostics.sample(3, 1100).status));
    TEST_ASSERT_EQUAL(static_cast<int>(Ads1115SampleStatus::Unavailable),
                      static_cast<int>(diagnostics.sample(3, 3100).status));
    bus.write_ok = false;
    diagnostics.tick(1200);
    TEST_ASSERT_EQUAL(static_cast<int>(Ads1115SampleStatus::Unavailable),
                      static_cast<int>(diagnostics.sample(3, 1200).status));
}

int runTests() {
    UNITY_BEGIN();
    RUN_TEST(test_disabled_does_not_touch_bus);
    RUN_TEST(test_samples_channels_and_expires_stale_values);
    RUN_TEST(test_bus_failure_invalidates_and_retries);
    RUN_TEST(test_timeout_and_unexpected_configuration_are_reported);
    RUN_TEST(test_negative_and_saturated_codes_are_invalid);
    RUN_TEST(test_read_failure_and_address_change_clear_old_samples);
    RUN_TEST(test_failed_bus_initialization_retries);
    RUN_TEST(test_a3_invalid_stale_and_bus_failure_are_unavailable);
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
