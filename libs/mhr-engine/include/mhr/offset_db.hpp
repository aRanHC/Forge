#pragma once

#include "mhr/types.hpp"

#include <optional>
#include <string>
#include <vector>

namespace mhr {

// Known memory structure for a specific game version
struct GameVersion {
    std::string version;     // e.g. "16.0.0"
    SlotLayout layout;       // Fixed slot structure from RE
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
