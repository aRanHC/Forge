#pragma once

#include "mhr/types.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

#include <windows.h>

namespace mhr {

class Engine {
public:
    ~Engine();

    // Auto-detect MHR by executable name
    bool findProcess(const std::string& exeName);

    // Attach to a specific process by PID
    bool attach(DWORD pid);
    void detach();
    bool isAttached() const;
    DWORD attachedPid() const;

    // Scan process memory to locate item box using known item IDs
    bool scanItemBox(const ScanConfig& config);

    // Read the full item box from game memory
    std::vector<SlotEntry> readItemBox();

    // Batch-write changed quantities
    WriteResult writeQuantities(const DirtyMap& changes);

    // List running processes (for manual selection fallback)
    static std::vector<ProcessInfo> listProcesses();

private:
    // Parse raw memory bytes into SlotEntry vector
    static std::vector<SlotEntry> parseSlotData(
        const std::vector<uint8_t>& buffer,
        size_t slotStride,
        size_t itemIdOffset,
        size_t quantityOffset);

    // Convert quantity int to bytes at the right offset within a slot
    static std::vector<uint8_t> serializeQuantity(
        const std::vector<uint8_t>& slotBytes,
        size_t quantityOffset,
        int32_t newQuantity);

    bool isSlotReadable(uintptr_t addr) const;

    HANDLE processHandle_ = nullptr;
    DWORD pid_ = 0;
    SlotLayout layout_;
    uintptr_t itemBoxBase_ = 0;
    size_t itemBoxSize_ = 0;
};

} // namespace mhr
