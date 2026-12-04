#include <algorithm>
#include <limits>
#include <vector>

#ifdef ARDUINO
#include <Arduino.h>
#endif

#include <unity.h>

#include "sender_advisory_alarm.h"
#include "sender_advisory_nvs.h"
#include "sender_advisory_retention.h"
#include "sender_advisory_store.h"

#ifndef ARDUINO
#include <Preferences.h>
#endif

using namespace BoatEngine;

void setUp() {}
void tearDown() {}

SenderAdvisoryConfig lowPressureConfig() {
    SenderAdvisoryConfig config;
    config.enabled = true;
    config.threshold = 200000.0f;
    config.hysteresis = 20000.0f;
    config.activation_delay_ms = 1000;
    config.recovery_delay_ms = 500;
    config.max_observation_gap_ms = 1000;
    return config;
}

void test_low_pressure_requires_running_and_uses_delays_and_hysteresis() {
    SenderAdvisoryAlarm alarm(SenderAdvisoryKind::LowOilPressure);
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Disabled),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 100000,
                                                    EngineRunState::Running, 0)));
    alarm.restoreRetainedState(false);
    TEST_ASSERT_TRUE(alarm.configure(lowPressureConfig()));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Unknown),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 100000,
                                                    EngineRunState::Unknown, 0)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Suppressed),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 100000,
                                                    EngineRunState::Stopped, 1000)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Normal),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 200000,
                                                    EngineRunState::Running, 2000)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Pending),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 190000,
                                                    EngineRunState::Running, 2100)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Pending),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 190000,
                                                    EngineRunState::Running, 3099)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Active),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 190000,
                                                    EngineRunState::Running, 3100)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Active),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 210000,
                                                    EngineRunState::Running, 3200)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Active),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 220000,
                                                    EngineRunState::Running, 3300)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Active),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 220000,
                                                    EngineRunState::Running, 3799)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Normal),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 220000,
                                                    EngineRunState::Running, 3800)));
}

void test_data_loss_and_stopping_preserve_active_advisory() {
    SenderAdvisoryAlarm alarm(SenderAdvisoryKind::LowOilPressure);
    alarm.restoreRetainedState(false);
    SenderAdvisoryConfig config = lowPressureConfig();
    config.activation_delay_ms = 0;
    TEST_ASSERT_TRUE(alarm.configure(config));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Active),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 100000,
                                                    EngineRunState::Running, 0)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Unknown),
                      static_cast<int>(alarm.update(SenderReadingStatus::SampleStale, 0,
                                                    EngineRunState::Running, 100)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Active),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 100000,
                                                    EngineRunState::Running, 200)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Suppressed),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 230000,
                                                    EngineRunState::Stopped, 300)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Active),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 230000,
                                                    EngineRunState::Running, 400)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Unknown),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 230000,
                                                    EngineRunState::Unknown, 600)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Active),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 230000,
                                                    EngineRunState::Running, 900)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Normal),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 230000,
                                                    EngineRunState::Running, 1400)));
}

void test_high_temperature_does_not_depend_on_rpm() {
    SenderAdvisoryAlarm alarm(SenderAdvisoryKind::HighCoolantTemperature);
    alarm.restoreRetainedState(false);
    SenderAdvisoryConfig config;
    config.enabled = true;
    config.threshold = 373.15f;
    config.hysteresis = 5.0f;
    config.activation_delay_ms = 100;
    config.max_observation_gap_ms = 200;
    TEST_ASSERT_TRUE(alarm.configure(config));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Pending),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 380,
                                                    EngineRunState::Unknown, 0)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Active),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 380,
                                                    EngineRunState::Unknown, 100)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Active),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 370,
                                                    EngineRunState::Stopped, 200)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Normal),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 368,
                                                    EngineRunState::Unknown, 300)));
}

void test_pending_timer_resets_on_interruption_and_clock_regression() {
    SenderAdvisoryAlarm alarm(SenderAdvisoryKind::LowOilPressure);
    alarm.restoreRetainedState(false);
    TEST_ASSERT_TRUE(alarm.configure(lowPressureConfig()));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Pending),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 100000,
                                                    EngineRunState::Running, 1000)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Unknown),
                      static_cast<int>(alarm.update(SenderReadingStatus::SampleUnavailable, 0,
                                                    EngineRunState::Running, 1500)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Pending),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 100000,
                                                    EngineRunState::Running, 2000)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Pending),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 100000,
                                                    EngineRunState::Running, 1900)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Active),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 100000,
                                                    EngineRunState::Running, 2900)));
}

void test_invalid_configuration_and_input_do_not_report_safe() {
    SenderAdvisoryAlarm alarm(SenderAdvisoryKind::LowOilPressure);
    alarm.restoreRetainedState(false);
    SenderAdvisoryConfig config;
    config.enabled = true;
    TEST_ASSERT_FALSE(alarm.configure(config));
    config = lowPressureConfig();
    TEST_ASSERT_TRUE(alarm.configure(config));
    config.hysteresis = -1;
    TEST_ASSERT_FALSE(alarm.configure(config));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Unknown),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid,
                                                    std::numeric_limits<float>::quiet_NaN(),
                                                    EngineRunState::Running, 0)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Unknown),
                      static_cast<int>(alarm.update(SenderReadingStatus::InputUnknown, 250000,
                                                    EngineRunState::Running, 0)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Pending),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 190000,
                                                    EngineRunState::Running, 100)));
}

void test_reboot_requires_known_retained_state() {
    SenderAdvisoryAlarm alarm(SenderAdvisoryKind::LowOilPressure);
    SenderAdvisoryConfig config = lowPressureConfig();
    config.activation_delay_ms = 0;
    TEST_ASSERT_TRUE(alarm.configure(config));
    bool retained = false;
    TEST_ASSERT_FALSE(alarm.retainedState(retained));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Unknown),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 100000,
                                                    EngineRunState::Running, 0)));
    alarm.restoreRetainedState(false);
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Active),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 100000,
                                                    EngineRunState::Running, 1)));
    TEST_ASSERT_TRUE(alarm.retainedState(retained));
    TEST_ASSERT_TRUE(retained);

    SenderAdvisoryAlarm rebooted(SenderAdvisoryKind::LowOilPressure);
    TEST_ASSERT_TRUE(rebooted.configure(config));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Unknown),
                      static_cast<int>(rebooted.update(SenderReadingStatus::Valid, 230000,
                                                       EngineRunState::Running, 1000)));
    rebooted.restoreRetainedState(retained);
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Active),
                      static_cast<int>(rebooted.update(SenderReadingStatus::Valid, 230000,
                                                       EngineRunState::Running, 1000)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Normal),
                      static_cast<int>(rebooted.update(SenderReadingStatus::Valid, 230000,
                                                       EngineRunState::Running, 1500)));
}

void test_observation_gaps_reset_activation_and_recovery_timers() {
    SenderAdvisoryAlarm alarm(SenderAdvisoryKind::LowOilPressure);
    alarm.restoreRetainedState(false);
    SenderAdvisoryConfig config = lowPressureConfig();
    config.max_observation_gap_ms = 500;
    TEST_ASSERT_TRUE(alarm.configure(config));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Pending),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 100000,
                                                    EngineRunState::Running, 0)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Pending),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 100000,
                                                    EngineRunState::Running, 1000)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Pending),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 100000,
                                                    EngineRunState::Running, 1500)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Active),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 100000,
                                                    EngineRunState::Running, 2000)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Active),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 230000,
                                                    EngineRunState::Running, 2100)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Active),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 230000,
                                                    EngineRunState::Running, 3100)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Normal),
                      static_cast<int>(alarm.update(SenderReadingStatus::Valid, 230000,
                                                    EngineRunState::Running, 3600)));
}

class FakeAdvisoryStore : public SenderAdvisoryStore {
public:
    bool write(SenderAdvisoryKind, bool active) override {
        ++writes;
        if (write_succeeds || write_before_failure) {
            stored = active;
        }
        return write_succeeds;
    }

    bool read(SenderAdvisoryKind, bool& active) override {
        ++reads;
        if (!read_succeeds) {
            return false;
        }
        active = mismatch ? !stored : stored;
        return true;
    }

    bool stored = false;
    bool write_succeeds = true;
    bool write_before_failure = false;
    bool read_succeeds = true;
    bool mismatch = false;
    int writes = 0;
    int reads = 0;
};

void test_retention_reboot_never_trusts_saved_values() {
    FakeAdvisoryStore store;
    SenderAdvisoryConfig config = lowPressureConfig();
    config.activation_delay_ms = 0;

    for (bool saved : {false, true}) {
        store.stored = saved;
        SenderAdvisoryRetention rebooted(SenderAdvisoryKind::LowOilPressure, store);
        TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryRetentionResult::Applied),
                          static_cast<int>(rebooted.configure(config)));
        for (auto engine : {EngineRunState::Running, EngineRunState::Stopped}) {
            const auto result = rebooted.update(SenderReadingStatus::Valid, 230000, engine, 0);
            TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Unknown),
                              static_cast<int>(result.status));
            TEST_ASSERT_FALSE(result.storage_error);
        }
    }
    TEST_ASSERT_EQUAL(0, store.reads);
    TEST_ASSERT_EQUAL(0, store.writes);
}

void test_retention_persists_transitions_before_reporting_them() {
    FakeAdvisoryStore store;
    SenderAdvisoryRetention retention(SenderAdvisoryKind::LowOilPressure, store);
    SenderAdvisoryConfig config = lowPressureConfig();
    config.activation_delay_ms = 0;
    config.recovery_delay_ms = 0;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryRetentionResult::Applied),
                      static_cast<int>(retention.configure(config)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryRetentionResult::Applied),
                      static_cast<int>(retention.initialize(false)));
    TEST_ASSERT_EQUAL(1, store.writes);
    TEST_ASSERT_EQUAL(1, store.reads);
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryRetentionResult::AlreadyInitialized),
                      static_cast<int>(retention.initialize(false)));

    auto result = retention.update(SenderReadingStatus::Valid, 100000, EngineRunState::Running, 0);
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Active), static_cast<int>(result.status));
    TEST_ASSERT_FALSE(result.storage_error);
    TEST_ASSERT_TRUE(store.stored);
    TEST_ASSERT_EQUAL(2, store.writes);
    result = retention.update(SenderReadingStatus::SampleStale, 0, EngineRunState::Running, 1);
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Unknown), static_cast<int>(result.status));
    TEST_ASSERT_EQUAL(2, store.writes);
    result = retention.update(SenderReadingStatus::Valid, 230000, EngineRunState::Running, 2);
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Normal), static_cast<int>(result.status));
    TEST_ASSERT_FALSE(store.stored);
    TEST_ASSERT_EQUAL(3, store.writes);
    TEST_ASSERT_EQUAL(3, store.reads);

    retention.update(SenderReadingStatus::Valid, 100000, EngineRunState::Running, 3);
    TEST_ASSERT_TRUE(store.stored);
    config.enabled = false;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryRetentionResult::Applied),
                      static_cast<int>(retention.configure(config)));
    TEST_ASSERT_FALSE(store.stored);
    TEST_ASSERT_EQUAL(5, store.writes);
}

void test_retention_storage_failures_lock_state_unknown() {
    for (int failure = 0; failure < 3; ++failure) {
        FakeAdvisoryStore store;
        SenderAdvisoryRetention retention(SenderAdvisoryKind::LowOilPressure, store);
        SenderAdvisoryConfig config = lowPressureConfig();
        config.activation_delay_ms = 0;
        TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryRetentionResult::Applied),
                          static_cast<int>(retention.configure(config)));
        TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryRetentionResult::Applied),
                          static_cast<int>(retention.initialize(false)));
        store.write_succeeds = failure != 0;
        store.read_succeeds = failure != 1;
        store.mismatch = failure == 2;
        auto result = retention.update(SenderReadingStatus::Valid, 100000, EngineRunState::Running, 0);
        TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Unknown), static_cast<int>(result.status));
        TEST_ASSERT_TRUE(result.storage_error);
        store.write_succeeds = true;
        store.read_succeeds = true;
        store.mismatch = false;
        TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryRetentionResult::StorageError),
                          static_cast<int>(retention.initialize(false)));
        TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryRetentionResult::StorageError),
                          static_cast<int>(retention.configure(config)));
        result = retention.update(SenderReadingStatus::Valid, 230000, EngineRunState::Running, 1);
        TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Unknown), static_cast<int>(result.status));
        TEST_ASSERT_TRUE(result.storage_error);
    }
}

void test_retention_does_not_report_recovery_or_disable_on_failed_write() {
    for (bool disable : {false, true}) {
        FakeAdvisoryStore store;
        SenderAdvisoryRetention retention(SenderAdvisoryKind::LowOilPressure, store);
        SenderAdvisoryConfig config = lowPressureConfig();
        config.recovery_delay_ms = 0;
        TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryRetentionResult::Applied),
                          static_cast<int>(retention.configure(config)));
        TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryRetentionResult::Applied),
                          static_cast<int>(retention.initialize(true)));
        store.write_succeeds = false;
        if (disable) {
            config.enabled = false;
            TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryRetentionResult::StorageError),
                              static_cast<int>(retention.configure(config)));
        } else {
            const auto result = retention.update(
                SenderReadingStatus::Valid, 230000, EngineRunState::Running, 0);
            TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Unknown), static_cast<int>(result.status));
            TEST_ASSERT_TRUE(result.storage_error);
        }
        TEST_ASSERT_TRUE(store.stored);
        const auto result = retention.update(
            SenderReadingStatus::Valid, 230000, EngineRunState::Running, 1);
        TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Unknown), static_cast<int>(result.status));
        TEST_ASSERT_TRUE(result.storage_error);
    }
}

void test_retention_failed_initialization_cannot_be_retried() {
    FakeAdvisoryStore store;
    store.read_succeeds = false;
    SenderAdvisoryRetention retention(SenderAdvisoryKind::HighCoolantTemperature, store);
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryRetentionResult::StorageError),
                      static_cast<int>(retention.initialize(false)));
    store.read_succeeds = true;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryRetentionResult::StorageError),
                      static_cast<int>(retention.initialize(false)));
    const auto result = retention.update(SenderReadingStatus::Valid, 300, EngineRunState::Running, 0);
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Unknown), static_cast<int>(result.status));
    TEST_ASSERT_TRUE(result.storage_error);
}

void test_retention_interrupted_write_cannot_make_restart_normal() {
    FakeAdvisoryStore store;
    SenderAdvisoryRetention retention(SenderAdvisoryKind::LowOilPressure, store);
    SenderAdvisoryConfig config = lowPressureConfig();
    config.activation_delay_ms = 0;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryRetentionResult::Applied),
                      static_cast<int>(retention.configure(config)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryRetentionResult::Applied),
                      static_cast<int>(retention.initialize(false)));
    store.write_succeeds = false;
    store.write_before_failure = true;
    const auto interrupted = retention.update(
        SenderReadingStatus::Valid, 100000, EngineRunState::Running, 0);
    TEST_ASSERT_TRUE(interrupted.storage_error);
    TEST_ASSERT_TRUE(store.stored);

    SenderAdvisoryRetention rebooted(SenderAdvisoryKind::LowOilPressure, store);
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryRetentionResult::Applied),
                      static_cast<int>(rebooted.configure(config)));
    const auto result = rebooted.update(
        SenderReadingStatus::Valid, 230000, EngineRunState::Running, 1);
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Unknown), static_cast<int>(result.status));
    TEST_ASSERT_FALSE(result.storage_error);
}

class FakeAdvisoryRecordIO : public SenderAdvisoryRecordIO {
public:
    bool write(SenderAdvisoryKind kind, const uint8_t* data, size_t size) override {
        const int index = channel(kind);
        if (index < 0 || !write_succeeds) {
            return false;
        }
        records[index].assign(data, data + size);
        return true;
    }

    bool read(SenderAdvisoryKind kind, uint8_t* data, size_t size) override {
        const int index = channel(kind);
        if (index < 0 || !read_succeeds || records[index].size() != size) {
            return false;
        }
        std::copy(records[index].begin(), records[index].end(), data);
        return true;
    }

    static int channel(SenderAdvisoryKind kind) {
        if (kind == SenderAdvisoryKind::LowOilPressure) {
            return 0;
        }
        if (kind == SenderAdvisoryKind::HighCoolantTemperature) {
            return 1;
        }
        return -1;
    }

    std::vector<uint8_t> records[2];
    bool write_succeeds = true;
    bool read_succeeds = true;
};

void test_advisory_record_channels_are_independent_and_reject_wrong_channel() {
    FakeAdvisoryRecordIO io;
    SenderAdvisoryRecordStore store(io);
    const auto oil = SenderAdvisoryKind::LowOilPressure;
    const auto temperature = SenderAdvisoryKind::HighCoolantTemperature;
    bool active = true;
    TEST_ASSERT_FALSE(store.read(oil, active));
    TEST_ASSERT_TRUE(active);
    TEST_ASSERT_TRUE(store.write(oil, false));
    TEST_ASSERT_TRUE(store.write(temperature, true));
    TEST_ASSERT_TRUE(store.read(oil, active));
    TEST_ASSERT_FALSE(active);
    TEST_ASSERT_TRUE(store.read(temperature, active));
    TEST_ASSERT_TRUE(active);

    io.records[0] = io.records[1];
    active = false;
    TEST_ASSERT_FALSE(store.read(oil, active));
    TEST_ASSERT_FALSE(active);
    const auto invalid = static_cast<SenderAdvisoryKind>(-1);
    TEST_ASSERT_FALSE(store.write(invalid, true));
    TEST_ASSERT_FALSE(store.read(invalid, active));
}

void test_advisory_record_rejects_single_bit_corruption() {
    FakeAdvisoryRecordIO io;
    SenderAdvisoryRecordStore store(io);
    for (auto kind : {SenderAdvisoryKind::LowOilPressure,
                      SenderAdvisoryKind::HighCoolantTemperature}) {
        const int channel = FakeAdvisoryRecordIO::channel(kind);
        for (bool state : {false, true}) {
            TEST_ASSERT_TRUE(store.write(kind, state));
            const auto valid = io.records[channel];
            for (size_t byte = 0; byte < valid.size(); ++byte) {
                for (unsigned int bit = 0; bit < 8; ++bit) {
                    io.records[channel] = valid;
                    io.records[channel][byte] ^= static_cast<uint8_t>(1u << bit);
                    bool active = !state;
                    TEST_ASSERT_FALSE(store.read(kind, active));
                    TEST_ASSERT_EQUAL(!state, active);
                }
            }
        }
    }
}

void test_advisory_record_io_failures_are_reported() {
    FakeAdvisoryRecordIO io;
    SenderAdvisoryRecordStore store(io);
    const auto oil = SenderAdvisoryKind::LowOilPressure;
    TEST_ASSERT_TRUE(store.write(oil, true));
    io.records[0].pop_back();
    bool active = false;
    TEST_ASSERT_FALSE(store.read(oil, active));
    TEST_ASSERT_FALSE(active);
    io.write_succeeds = false;
    TEST_ASSERT_FALSE(store.write(oil, false));
    io.write_succeeds = true;
    TEST_ASSERT_TRUE(store.write(oil, true));
    io.read_succeeds = false;
    TEST_ASSERT_FALSE(store.read(oil, active));
    TEST_ASSERT_FALSE(active);
}

void test_record_store_failure_locks_retention_and_restart_stays_unknown() {
    FakeAdvisoryRecordIO io;
    SenderAdvisoryRecordStore store(io);
    SenderAdvisoryRetention retention(SenderAdvisoryKind::LowOilPressure, store);
    SenderAdvisoryConfig config = lowPressureConfig();
    config.activation_delay_ms = 0;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryRetentionResult::Applied),
                      static_cast<int>(retention.configure(config)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryRetentionResult::Applied),
                      static_cast<int>(retention.initialize(false)));
    io.write_succeeds = false;
    const auto result = retention.update(
        SenderReadingStatus::Valid, 100000, EngineRunState::Running, 0);
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Unknown), static_cast<int>(result.status));
    TEST_ASSERT_TRUE(result.storage_error);

    SenderAdvisoryRetention rebooted(SenderAdvisoryKind::LowOilPressure, store);
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryRetentionResult::Applied),
                      static_cast<int>(rebooted.configure(config)));
    const auto restarted = rebooted.update(
        SenderReadingStatus::Valid, 230000, EngineRunState::Running, 1);
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Unknown), static_cast<int>(restarted.status));
    TEST_ASSERT_FALSE(restarted.storage_error);
}

void test_retention_selects_its_own_channel_when_sharing_store() {
    FakeAdvisoryRecordIO io;
    SenderAdvisoryRecordStore store(io);
    SenderAdvisoryRetention oil(SenderAdvisoryKind::LowOilPressure, store);
    SenderAdvisoryRetention temperature(SenderAdvisoryKind::HighCoolantTemperature, store);
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryRetentionResult::Applied),
                      static_cast<int>(oil.initialize(false)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryRetentionResult::Applied),
                      static_cast<int>(temperature.initialize(true)));
    bool active = true;
    TEST_ASSERT_TRUE(store.read(SenderAdvisoryKind::LowOilPressure, active));
    TEST_ASSERT_FALSE(active);
    TEST_ASSERT_TRUE(store.read(SenderAdvisoryKind::HighCoolantTemperature, active));
    TEST_ASSERT_TRUE(active);
}

#ifndef ARDUINO
void test_nvs_adapter_separates_channels_and_preserves_engine_hours() {
    PreferencesMock& mock = preferencesMock();
    mock = PreferencesMock{};
    const std::vector<uint8_t> engine_hours = {1, 2, 3, 4};
    mock.namespaces["engine-hours"]["runtime_ms"] = engine_hours;
    SenderAdvisoryNvs nvs;
    SenderAdvisoryRecordStore store(nvs);
    const auto oil = SenderAdvisoryKind::LowOilPressure;
    const auto temperature = SenderAdvisoryKind::HighCoolantTemperature;
    bool active = true;
    TEST_ASSERT_FALSE(store.read(oil, active));
    TEST_ASSERT_TRUE(active);
    TEST_ASSERT_TRUE(store.write(oil, false));
    TEST_ASSERT_TRUE(store.write(temperature, true));
    TEST_ASSERT_TRUE(store.read(oil, active));
    TEST_ASSERT_FALSE(active);
    TEST_ASSERT_TRUE(store.read(temperature, active));
    TEST_ASSERT_TRUE(active);
    TEST_ASSERT_TRUE(mock.namespaces["engine-hours"]["runtime_ms"] == engine_hours);
    TEST_ASSERT_EQUAL(2, mock.namespaces["sender-alarm"].size());
    TEST_ASSERT_EQUAL(mock.begins - 1, mock.ends);
}

void test_nvs_adapter_reports_open_short_io_and_invalid_record() {
    PreferencesMock& mock = preferencesMock();
    mock = PreferencesMock{};
    SenderAdvisoryNvs nvs;
    SenderAdvisoryRecordStore store(nvs);
    const auto oil = SenderAdvisoryKind::LowOilPressure;
    bool active = true;
    mock.fail_begin = true;
    TEST_ASSERT_FALSE(store.write(oil, false));
    TEST_ASSERT_FALSE(store.read(oil, active));
    TEST_ASSERT_EQUAL(0, mock.ends);
    mock.fail_begin = false;
    mock.max_write = 4;
    TEST_ASSERT_FALSE(store.write(oil, false));
    TEST_ASSERT_FALSE(store.read(oil, active));
    TEST_ASSERT_TRUE(active);
    mock.max_write = std::numeric_limits<size_t>::max();
    TEST_ASSERT_TRUE(store.write(oil, false));
    mock.max_read = 4;
    TEST_ASSERT_FALSE(store.read(oil, active));
    TEST_ASSERT_TRUE(active);
    mock.max_read = std::numeric_limits<size_t>::max();
    mock.namespaces["sender-alarm"]["oil"][0] ^= 1;
    TEST_ASSERT_FALSE(store.read(oil, active));
    TEST_ASSERT_TRUE(active);
    TEST_ASSERT_EQUAL(mock.begins - 2, mock.ends);
}

void test_nvs_failure_and_rollback_remain_unknown_after_restart() {
    PreferencesMock& mock = preferencesMock();
    mock = PreferencesMock{};
    SenderAdvisoryNvs nvs;
    SenderAdvisoryRecordStore store(nvs);
    SenderAdvisoryRetention retention(SenderAdvisoryKind::LowOilPressure, store);
    SenderAdvisoryConfig config = lowPressureConfig();
    config.activation_delay_ms = 0;
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryRetentionResult::Applied),
                      static_cast<int>(retention.configure(config)));
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryRetentionResult::Applied),
                      static_cast<int>(retention.initialize(false)));
    const auto stale_normal = mock.namespaces["sender-alarm"]["oil"];
    mock.max_write = 4;
    auto result = retention.update(
        SenderReadingStatus::Valid, 100000, EngineRunState::Running, 0);
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Unknown), static_cast<int>(result.status));
    TEST_ASSERT_TRUE(result.storage_error);

    mock.namespaces["sender-alarm"]["oil"] = stale_normal;
    const unsigned int reads_before_restart = mock.reads;
    SenderAdvisoryRetention rebooted(SenderAdvisoryKind::LowOilPressure, store);
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryRetentionResult::Applied),
                      static_cast<int>(rebooted.configure(config)));
    result = rebooted.update(SenderReadingStatus::Valid, 230000, EngineRunState::Running, 1);
    TEST_ASSERT_EQUAL(static_cast<int>(SenderAdvisoryStatus::Unknown), static_cast<int>(result.status));
    TEST_ASSERT_FALSE(result.storage_error);
    TEST_ASSERT_EQUAL(reads_before_restart, mock.reads);
}
#endif

int runTests() {
    UNITY_BEGIN();
    RUN_TEST(test_low_pressure_requires_running_and_uses_delays_and_hysteresis);
    RUN_TEST(test_data_loss_and_stopping_preserve_active_advisory);
    RUN_TEST(test_high_temperature_does_not_depend_on_rpm);
    RUN_TEST(test_pending_timer_resets_on_interruption_and_clock_regression);
    RUN_TEST(test_invalid_configuration_and_input_do_not_report_safe);
    RUN_TEST(test_reboot_requires_known_retained_state);
    RUN_TEST(test_observation_gaps_reset_activation_and_recovery_timers);
    RUN_TEST(test_retention_reboot_never_trusts_saved_values);
    RUN_TEST(test_retention_persists_transitions_before_reporting_them);
    RUN_TEST(test_retention_storage_failures_lock_state_unknown);
    RUN_TEST(test_retention_does_not_report_recovery_or_disable_on_failed_write);
    RUN_TEST(test_retention_failed_initialization_cannot_be_retried);
    RUN_TEST(test_retention_interrupted_write_cannot_make_restart_normal);
    RUN_TEST(test_advisory_record_channels_are_independent_and_reject_wrong_channel);
    RUN_TEST(test_advisory_record_rejects_single_bit_corruption);
    RUN_TEST(test_advisory_record_io_failures_are_reported);
    RUN_TEST(test_record_store_failure_locks_retention_and_restart_stays_unknown);
    RUN_TEST(test_retention_selects_its_own_channel_when_sharing_store);
#ifndef ARDUINO
    RUN_TEST(test_nvs_adapter_separates_channels_and_preserves_engine_hours);
    RUN_TEST(test_nvs_adapter_reports_open_short_io_and_invalid_record);
    RUN_TEST(test_nvs_failure_and_rollback_remain_unknown_after_restart);
#endif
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
