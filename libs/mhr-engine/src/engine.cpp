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
    detach();

    processHandle_ = OpenProcess(
        PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION,
        FALSE, pid);

    if (!processHandle_) return false;

    pid_ = pid;
    itemBoxBase_ = 0;
    itemBoxSize_ = 0;

    auto ver = OffsetDatabase::instance().lookup("16.0.0");
    if (!ver.has_value()) {
        detach();
        return false;
    }
    layout_ = ver->layout;

    return true;
}

void Engine::detach() {
    if (processHandle_) {
        CloseHandle(processHandle_);
        processHandle_ = nullptr;
    }
    pid_ = 0;
    itemBoxBase_ = 0;
    itemBoxSize_ = 0;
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

bool Engine::isSlotReadable(uintptr_t addr) const {
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQueryEx(processHandle_, reinterpret_cast<LPCVOID>(addr),
            &mbi, sizeof(mbi))) return false;
    return mbi.State == MEM_COMMIT
        && (mbi.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY));
}

bool Engine::scanItemBox(const ScanConfig& config) {
    if (!isAttached() || config.knownIds.empty()) return false;

    std::unordered_set<int32_t> idSet(config.knownIds.begin(), config.knownIds.end());

    const size_t slotLen = layout_.slotStride;
    const size_t matchBytes = config.minMatches * slotLen;
    const size_t scanChunk = 64 * 1024; // 64KB per read

    uintptr_t addr = 0;
    MEMORY_BASIC_INFORMATION mbi;

    while (VirtualQueryEx(processHandle_, reinterpret_cast<LPCVOID>(addr),
            &mbi, sizeof(mbi))) {
        if (mbi.State == MEM_COMMIT
            && mbi.RegionSize >= matchBytes
            && mbi.RegionSize <= 64 * 1024 * 1024 // skip huge regions
            && (mbi.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY)))
        {
            std::vector<uint8_t> buf(mbi.RegionSize);
            SIZE_T bytesRead = 0;
            if (ReadProcessMemory(processHandle_, mbi.BaseAddress,
                    buf.data(), mbi.RegionSize, &bytesRead))
            {
                const uint8_t* base = buf.data();
                const size_t limit = bytesRead - matchBytes;

                for (size_t off = 0; off <= limit; off += 4) {
                    size_t matches = 0;
                    for (size_t s = 0; s < config.minMatches; ++s) {
                        const uint8_t* slotPtr = base + off + s * slotLen;
                        int32_t id = 0;
                        std::memcpy(&id,
                            slotPtr + layout_.itemIdOffset,
                            sizeof(int32_t));
                        int32_t qty = 0;
                        std::memcpy(&qty,
                            slotPtr + layout_.quantityOffset,
                            sizeof(int32_t));
                        // Require both: known ID AND reasonable quantity
                        if (idSet.count(id) && qty >= 0 && qty <= 9999) {
                            ++matches;
                        } else {
                            break;
                        }
                    }
                    if (matches >= config.minMatches) {
                        itemBoxBase_ = reinterpret_cast<uintptr_t>(mbi.BaseAddress)
                            + off - layout_.itemIdOffset;
                        itemBoxSize_ = config.maxSlots * slotLen;
                        return true;
                    }
                }
            }
        }
        addr = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
    }

    return false;
}

std::vector<SlotEntry> Engine::readItemBox() {
    if (!isAttached() || itemBoxBase_ == 0) return {};

    std::vector<uint8_t> buffer(itemBoxSize_);
    SIZE_T bytesRead = 0;

    if (!ReadProcessMemory(processHandle_,
            reinterpret_cast<LPCVOID>(itemBoxBase_),
            buffer.data(), itemBoxSize_, &bytesRead)) {
        return {};
    }

    buffer.resize(bytesRead);
    return parseSlotData(buffer, layout_.slotStride,
        layout_.itemIdOffset, layout_.quantityOffset);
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

    if (!isAttached() || itemBoxBase_ == 0) {
        result.success = false;
        result.errorMessage = "Not attached or item box not scanned";
        return result;
    }

    for (const auto& [slotIndex, newQuantity] : changes) {
        uintptr_t slotAddr = itemBoxBase_ +
            (static_cast<uintptr_t>(slotIndex) * layout_.slotStride);

        std::vector<uint8_t> slotBytes(layout_.slotStride);
        SIZE_T bytesRead = 0;
        if (!ReadProcessMemory(processHandle_,
                reinterpret_cast<LPCVOID>(slotAddr),
                slotBytes.data(), layout_.slotStride, &bytesRead)) {
            result.success = false;
            result.failedSlots.push_back(slotIndex);
            continue;
        }

        auto patched = serializeQuantity(slotBytes, layout_.quantityOffset, newQuantity);

        SIZE_T bytesWritten = 0;
        if (!WriteProcessMemory(processHandle_,
                reinterpret_cast<LPVOID>(slotAddr),
                patched.data(), layout_.slotStride, &bytesWritten)) {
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
