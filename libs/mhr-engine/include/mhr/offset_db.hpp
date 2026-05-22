#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace mhr {

struct GameVersion {
    std::string version;    // e.g. "16.0.0"
    uintptr_t itemBoxBase;  // Base address of item box data in memory
    size_t itemBoxSize;     // Total size of item box memory block
    size_t slotStride;      // Bytes per item slot
    size_t itemIdOffset;    // Offset within slot to item ID
    size_t quantityOffset;  // Offset within slot to quantity
};

class OffsetDatabase {
public:
    static OffsetDatabase& instance();

    std::optional<GameVersion> lookup(const std::string& version) const;
    const std::vector<GameVersion>& allVersions() const;

private:
    OffsetDatabase();
    std::vector<GameVersion> versions_;
};

} // namespace mhr
