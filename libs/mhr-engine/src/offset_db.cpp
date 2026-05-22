#include "mhr/offset_db.hpp"

namespace mhr {

OffsetDatabase& OffsetDatabase::instance() {
    static OffsetDatabase db;
    return db;
}

OffsetDatabase::OffsetDatabase() {
    // v16.0.0 — placeholder offsets (to be filled after reverse-engineering)
    versions_.push_back({
        .version = "16.0.0",
        .itemBoxBase = 0x0,        // TODO: fill after RE
        .itemBoxSize = 0x0,        // TODO: fill after RE
        .slotStride = 0x0,         // TODO: fill after RE
        .itemIdOffset = 0x0,       // TODO: fill after RE
        .quantityOffset = 0x0,     // TODO: fill after RE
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
