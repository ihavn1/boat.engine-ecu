#pragma once

#include <cstddef>
#include <cstdint>

namespace BoatEngine {

class FilesystemStartupStorage {
public:
    virtual ~FilesystemStartupStorage() = default;
    virtual bool mount() = 0;
    virtual size_t partitionSize() = 0;
    virtual bool readPartition(size_t offset, uint8_t* data, size_t length) = 0;
    virtual bool format() = 0;
};

enum class FilesystemStartupResult {
    Mounted,
    FormattedAndMounted,
    PartitionMissing,
    PartitionReadFailed,
    PartitionNotBlank,
    FormatFailed,
    MountAfterFormatFailed
};

FilesystemStartupResult initializeFilesystem(FilesystemStartupStorage& storage);

} // namespace BoatEngine
