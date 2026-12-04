#include "filesystem_startup.h"

namespace BoatEngine {

FilesystemStartupResult initializeFilesystem(FilesystemStartupStorage& storage) {
    if (storage.mount()) {
        return FilesystemStartupResult::Mounted;
    }

    const size_t size = storage.partitionSize();
    if (size == 0) {
        return FilesystemStartupResult::PartitionMissing;
    }

    uint8_t buffer[256];
    for (size_t offset = 0; offset < size;) {
        const size_t remaining = size - offset;
        const size_t length = remaining < sizeof(buffer) ? remaining : sizeof(buffer);
        if (!storage.readPartition(offset, buffer, length)) {
            return FilesystemStartupResult::PartitionReadFailed;
        }
        for (size_t i = 0; i < length; ++i) {
            if (buffer[i] != 0xff) {
                return FilesystemStartupResult::PartitionNotBlank;
            }
        }
        offset += length;
    }

    if (!storage.format()) {
        return FilesystemStartupResult::FormatFailed;
    }
    return storage.mount() ? FilesystemStartupResult::FormattedAndMounted
                           : FilesystemStartupResult::MountAfterFormatFailed;
}

} // namespace BoatEngine
