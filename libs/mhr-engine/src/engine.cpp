#include "mhr/engine.hpp"
#include "mhr/offset_db.hpp"

#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <tlhelp32.h>

namespace mhr {

Engine::~Engine() {
    detach();
}

bool Engine::findProcess(const std::string& exeName) {
    auto processes = listProcesses();
    auto it = std::find_if(processes.begin(), processes.end(),
        [&](const ProcessInfo& p) {
            return p.name.find(exeName) != std::string::npos;
        });
    if (it == processes.end()) return false;
    return attach(it->pid);
}

bool Engine::attach(DWORD pid) {
    detach(); // close previous handle if any

    processHandle_ = OpenProcess(
        PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION,
        FALSE, pid);

    if (!processHandle_) return false;

    pid_ = pid;

    // Load offsets for v16.0.0 (the target version for now)
    auto ver = OffsetDatabase::instance().lookup("16.0.0");
    if (!ver.has_value()) {
        detach();
        return false;
    }
    itemBoxBase_ = ver->itemBoxBase;
    itemBoxSize_ = ver->itemBoxSize;
    slotStride_ = ver->slotStride;
    itemIdOffset_ = ver->itemIdOffset;
    quantityOffset_ = ver->quantityOffset;

    return true;
}

void Engine::detach() {
    if (processHandle_) {
        CloseHandle(processHandle_);
        processHandle_ = nullptr;
    }
    pid_ = 0;
}

bool Engine::isAttached() const {
    if (!processHandle_) return false;
    DWORD exitCode = 0;
    if (!GetExitCodeProcess(processHandle_, &exitCode)) return false;
    return exitCode == STILL_ACTIVE;
}

DWORD Engine::attachedPid() const {
    return pid_;
}

std::vector<SlotEntry> Engine::readItemBox() {
    if (!isAttached()) return {};

    std::vector<uint8_t> buffer(itemBoxSize_);
    SIZE_T bytesRead = 0;

    if (!ReadProcessMemory(processHandle_,
            reinterpret_cast<LPCVOID>(itemBoxBase_),
            buffer.data(), itemBoxSize_, &bytesRead)) {
        return {};
    }

    buffer.resize(bytesRead);
    return parseSlotData(buffer, slotStride_, itemIdOffset_, quantityOffset_);
}

std::vector<SlotEntry> Engine::parseSlotData(
    const std::vector<uint8_t>& buffer,
    size_t slotStride,
    size_t itemIdOffset,
    size_t quantityOffset)
{
    std::vector<SlotEntry> slots;
    if (slotStride == 0) return slots;

    size_t slotCount = buffer.size() / slotStride;
    slots.reserve(slotCount);

    for (size_t i = 0; i < slotCount; ++i) {
        const uint8_t* slotPtr = buffer.data() + (i * slotStride);

        int32_t itemId = 0;
        std::memcpy(&itemId, slotPtr + itemIdOffset, sizeof(int32_t));

        // Skip empty slots (itemId == 0 means no item)
        if (itemId == 0) continue;

        int32_t quantity = 0;
        std::memcpy(&quantity, slotPtr + quantityOffset, sizeof(int32_t));

        slots.push_back({
            .slotIndex = static_cast<int32_t>(i),
            .itemId = itemId,
            .quantity = quantity
        });
    }

    return slots;
}

WriteResult Engine::writeQuantities(const DirtyMap& changes) {
    WriteResult result;

    if (!isAttached()) {
        result.success = false;
        result.errorMessage = "Not attached to game process";
        return result;
    }

    for (const auto& [slotIndex, newQuantity] : changes) {
        uintptr_t slotAddr = itemBoxBase_ + (static_cast<uintptr_t>(slotIndex) * slotStride_);

        // Read the full slot first
        std::vector<uint8_t> slotBytes(slotStride_);
        SIZE_T bytesRead = 0;
        if (!ReadProcessMemory(processHandle_,
                reinterpret_cast<LPCVOID>(slotAddr),
                slotBytes.data(), slotStride_, &bytesRead)) {
            result.success = false;
            result.failedSlots.push_back(slotIndex);
            continue;
        }

        // Patch the quantity field
        auto patched = serializeQuantity(slotBytes, quantityOffset_, newQuantity);

        // Write the entire slot back
        SIZE_T bytesWritten = 0;
        if (!WriteProcessMemory(processHandle_,
                reinterpret_cast<LPVOID>(slotAddr),
                patched.data(), slotStride_, &bytesWritten)) {
            result.success = false;
            result.failedSlots.push_back(slotIndex);
        }
    }

    if (!result.failedSlots.empty()) {
        result.errorMessage = "Failed to write " +
            std::to_string(result.failedSlots.size()) + " slot(s)";
    }

    return result;
}

std::vector<uint8_t> Engine::serializeQuantity(
    const std::vector<uint8_t>& slotBytes,
    size_t quantityOffset,
    int32_t newQuantity)
{
    auto patched = slotBytes;
    std::memcpy(patched.data() + quantityOffset, &newQuantity, sizeof(int32_t));
    return patched;
}

std::vector<ProcessInfo> Engine::listProcesses() {
    std::vector<ProcessInfo> result;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return result;

    PROCESSENTRY32W pe = {};
    pe.dwSize = sizeof(pe);

    if (Process32FirstW(snapshot, &pe)) {
        do {
            // Convert wide char name to UTF-8
            int len = WideCharToMultiByte(CP_UTF8, 0, pe.szExeFile, -1, nullptr, 0, nullptr, nullptr);
            std::string name(len, '\0');
            WideCharToMultiByte(CP_UTF8, 0, pe.szExeFile, -1, &name[0], len, nullptr, nullptr);
            name.resize(len - 1); // remove null terminator

            result.push_back({
                .pid = pe.th32ProcessID,
                .name = name,
                .windowTitle = ""  // Window title requires separate enumeration
            });
        } while (Process32NextW(snapshot, &pe));
    }

    CloseHandle(snapshot);
    return result;
}

} // namespace mhr
