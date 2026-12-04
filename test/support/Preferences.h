#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <map>
#include <string>
#include <vector>

struct PreferencesMock {
    using Records = std::map<std::string, std::vector<uint8_t>>;
    std::map<std::string, Records> namespaces;
    bool fail_begin = false;
    size_t max_write = std::numeric_limits<size_t>::max();
    size_t max_read = std::numeric_limits<size_t>::max();
    unsigned int begins = 0;
    unsigned int ends = 0;
    unsigned int reads = 0;
};

inline PreferencesMock& preferencesMock() {
    static PreferencesMock mock;
    return mock;
}

class Preferences {
public:
    bool begin(const char* name, bool read_only = false) {
        PreferencesMock& mock = preferencesMock();
        ++mock.begins;
        if (mock.fail_begin || (read_only && !mock.namespaces.count(name))) {
            return false;
        }
        name_ = name;
        read_only_ = read_only;
        if (!read_only) {
            mock.namespaces[name_];
        }
        open_ = true;
        return true;
    }

    void end() {
        if (open_) {
            ++preferencesMock().ends;
            open_ = false;
        }
    }

    size_t putBytes(const char* key, const void* value, size_t size) {
        if (!open_ || read_only_) {
            return 0;
        }
        PreferencesMock& mock = preferencesMock();
        const size_t written = std::min(size, mock.max_write);
        const uint8_t* bytes = static_cast<const uint8_t*>(value);
        mock.namespaces[name_][key] = std::vector<uint8_t>(bytes, bytes + written);
        return written;
    }

    size_t getBytesLength(const char* key) {
        if (!open_) {
            return 0;
        }
        const auto& records = preferencesMock().namespaces[name_];
        const auto it = records.find(key);
        return it == records.end() ? 0 : it->second.size();
    }

    size_t getBytes(const char* key, void* buffer, size_t size) {
        if (!open_) {
            return 0;
        }
        PreferencesMock& mock = preferencesMock();
        ++mock.reads;
        const auto& records = mock.namespaces[name_];
        const auto it = records.find(key);
        if (it == records.end()) {
            return 0;
        }
        const size_t count = std::min(std::min(size, it->second.size()), mock.max_read);
        if (count != 0) {
            std::memcpy(buffer, it->second.data(), count);
        }
        return count;
    }

private:
    std::string name_;
    bool read_only_ = false;
    bool open_ = false;
};
