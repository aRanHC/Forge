#include "mhr/offset_db.hpp"

namespace mhr {

OffsetDatabase& OffsetDatabase::instance() {
    static OffsetDatabase db;
    return db;
}

OffsetDatabase::OffsetDatabase() {
    // v16.0.0 — slot layout from RE (itemBoxBase found dynamically via scan)
    versions_.push_back({
        .version = "16.0.0",
        .layout = {
            .slotStride = 0x60,       // 96 bytes per slot
            .itemIdOffset = 0x0,      // ID at start of slot
            .quantityOffset = 0x4,    // Quantity 4 bytes after ID
        },
    });
}

std::optional<GameVersion> OffsetDatabase::lookup(const std::string& version) const {
    for (const auto& v : versions_) {
        if (v.version == version) return v;
    }
    return std::nullopt;
}

const std::vector<GameVersion>& OffsetDatabase::allVersions() const {
    return versions_;
}

} // namespace mhr
