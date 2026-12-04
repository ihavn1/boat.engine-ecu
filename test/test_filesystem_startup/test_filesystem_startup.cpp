#include <algorithm>
#include <vector>

#ifdef ARDUINO
#include <Arduino.h>
#endif

#include <unity.h>

#include "filesystem_startup.h"

using namespace BoatEngine;

void setUp() {}
void tearDown() {}

namespace {

class FakeStorage : public FilesystemStartupStorage {
public:
    bool mount() override {
        ++mount_calls;
        return mount_calls == 1 ? initial_mount_ok : subsequent_mount_ok;
    }

    size_t partitionSize() override { return bytes.size(); }

    bool readPartition(size_t offset, uint8_t* data, size_t length) override {
        ++read_calls;
        if (read_calls == fail_read_call || offset > bytes.size() ||
            length > bytes.size() - offset) {
            return false;
        }
        std::copy(bytes.begin() + offset, bytes.begin() + offset + length, data);
        return true;
    }

    bool format() override {
        ++format_calls;
        return format_ok;
    }

    std::vector<uint8_t> bytes = std::vector<uint8_t>(513, 0xff);
    bool initial_mount_ok = false;
    bool subsequent_mount_ok = true;
    bool format_ok = true;
    int fail_read_call = 0;
    int mount_calls = 0;
    int read_calls = 0;
    int format_calls = 0;
};

void test_existing_filesystem_mounts_without_inspection_or_format() {
    FakeStorage storage;
    storage.initial_mount_ok = true;
    TEST_ASSERT_EQUAL(static_cast<int>(FilesystemStartupResult::Mounted),
                      static_cast<int>(initializeFilesystem(storage)));
    TEST_ASSERT_EQUAL(1, storage.mount_calls);
    TEST_ASSERT_EQUAL(0, storage.read_calls);
    TEST_ASSERT_EQUAL(0, storage.format_calls);
}

void test_blank_partition_is_fully_checked_before_format() {
    FakeStorage storage;
    TEST_ASSERT_EQUAL(static_cast<int>(FilesystemStartupResult::FormattedAndMounted),
                      static_cast<int>(initializeFilesystem(storage)));
    TEST_ASSERT_EQUAL(3, storage.read_calls);
    TEST_ASSERT_EQUAL(1, storage.format_calls);
    TEST_ASSERT_EQUAL(2, storage.mount_calls);
}

void test_nonblank_final_byte_blocks_format() {
    FakeStorage storage;
    storage.bytes.back() = 0xfe;
    TEST_ASSERT_EQUAL(static_cast<int>(FilesystemStartupResult::PartitionNotBlank),
                      static_cast<int>(initializeFilesystem(storage)));
    TEST_ASSERT_EQUAL(3, storage.read_calls);
    TEST_ASSERT_EQUAL(0, storage.format_calls);
    TEST_ASSERT_EQUAL(1, storage.mount_calls);
}

void test_missing_partition_and_read_failure_block_format() {
    FakeStorage missing;
    missing.bytes.clear();
    TEST_ASSERT_EQUAL(static_cast<int>(FilesystemStartupResult::PartitionMissing),
                      static_cast<int>(initializeFilesystem(missing)));
    TEST_ASSERT_EQUAL(0, missing.format_calls);

    FakeStorage unreadable;
    unreadable.fail_read_call = 2;
    TEST_ASSERT_EQUAL(static_cast<int>(FilesystemStartupResult::PartitionReadFailed),
                      static_cast<int>(initializeFilesystem(unreadable)));
    TEST_ASSERT_EQUAL(0, unreadable.format_calls);
    TEST_ASSERT_EQUAL(1, unreadable.mount_calls);
}

void test_format_and_remount_failures_stop_startup() {
    FakeStorage format_failure;
    format_failure.format_ok = false;
    TEST_ASSERT_EQUAL(static_cast<int>(FilesystemStartupResult::FormatFailed),
                      static_cast<int>(initializeFilesystem(format_failure)));
    TEST_ASSERT_EQUAL(1, format_failure.mount_calls);

    FakeStorage mount_failure;
    mount_failure.subsequent_mount_ok = false;
    TEST_ASSERT_EQUAL(static_cast<int>(FilesystemStartupResult::MountAfterFormatFailed),
                      static_cast<int>(initializeFilesystem(mount_failure)));
    TEST_ASSERT_EQUAL(1, mount_failure.format_calls);
    TEST_ASSERT_EQUAL(2, mount_failure.mount_calls);
}

int runTests() {
    UNITY_BEGIN();
    RUN_TEST(test_existing_filesystem_mounts_without_inspection_or_format);
    RUN_TEST(test_blank_partition_is_fully_checked_before_format);
    RUN_TEST(test_nonblank_final_byte_blocks_format);
    RUN_TEST(test_missing_partition_and_read_failure_block_format);
    RUN_TEST(test_format_and_remount_failures_stop_startup);
    return UNITY_END();
}

} // namespace

#ifdef ARDUINO
void setup() {
    delay(2000);
    runTests();
}

void loop() {}
#else
int main(int, char**) {
    return runTests();
}
#endif
