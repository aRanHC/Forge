#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace mhr {

// Raw slot entry read from game memory
struct SlotEntry {
    int32_t slotIndex = -1;  // Item box slot index
    int32_t itemId = 0;      // In-game item ID
    int32_t quantity = 0;    // Current quantity in box
};

// Item metadata from data/items.json
struct ItemInfo {
    int32_t id = 0;
    std::string name;
    std::string category;  // Consume, Material, Ammo, etc.
    std::string rare;      // Ra1 through Ra10
    int32_t maxCarry = 0;
};

// Result of a batch write operation
struct WriteResult {
    bool success = true;
    std::vector<int32_t> failedSlots;
    std::string errorMessage;
};

// Process info for manual selection dialog
struct ProcessInfo {
    uint32_t pid = 0;
    std::string name;
    std::string windowTitle;
};

// Dirty entry: slot → new quantity (user edits)
using DirtyMap = std::map<int32_t, int32_t>;

// Merged display row: slot data + item metadata
struct DisplayItem {
    SlotEntry slot;     // Live data from memory
    ItemInfo info;      // Static metadata from JSON
    bool dirty = false; // User has edited quantity
};

} // namespace mhr
