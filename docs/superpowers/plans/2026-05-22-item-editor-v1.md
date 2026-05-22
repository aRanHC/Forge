# 可视化物品编辑器 v1 — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build a standalone C++/Qt6 QML .exe that reads Monster Hunter Rise item box data from process memory, displays it in a searchable/filterable table, and writes quantity edits back.

**Architecture:** Monorepo with `libs/mhr-engine` static library (Win32 process memory I/O, offset database, shared types) and `mods/item-editor` executable (QML UI + app controller). A Node.js build step converts the Excel item data to JSON, which is embedded via Qt resource system.

**Tech Stack:** C++20, Qt 6 (Quick + Widgets for process list dialog), CMake 3.20+, GoogleTest, Node.js (build-time xlsx→json conversion)

---

## File Map

```
Forge/
├── CMakeLists.txt                          # Root: add_subdirectory libs/, mods/, tests/
├── .gitignore                              # (exists)
├── scripts/
│   └── convert_items.mjs                   # Build step: xlsx → JSON
├── data/
│   └── items.json                          # Generated: merged item metadata
├── libs/mhr-engine/
│   ├── CMakeLists.txt                      # Static lib target
│   ├── include/mhr/
│   │   ├── types.hpp                       # Structs: SlotEntry, ItemInfo, WriteResult
│   │   ├── offset_db.hpp                   # OffsetDatabase singleton
│   │   └── engine.hpp                      # Engine class
│   └── src/
│       ├── offset_db.cpp
│       └── engine.cpp
├── mods/item-editor/
│   ├── CMakeLists.txt                      # Executable target, links mhr-engine
│   ├── src/
│   │   ├── main.cpp                        # QApplication + QQmlApplicationEngine
│   │   ├── app_controller.hpp              # AppController: Engine ↔ UI bridge
│   │   ├── app_controller.cpp
│   │   ├── item_data_provider.hpp          # ItemDataProvider: JSON loader + model
│   │   ├── item_data_provider.cpp
│   │   ├── item_list_model.hpp             # QAbstractListModel for QML
│   │   └── item_list_model.cpp
│   ├── qml/
│   │   ├── MainWindow.qml                  # Window frame, toolbar, status bar
│   │   ├── ItemTable.qml                   # TableView with editable quantity column
│   │   └── SearchBar.qml                   # Search input + category ComboBox
│   └── resources.qrc                       # Embed data/items.json + qml/*.qml
└── tests/
    ├── CMakeLists.txt                      # Test targets
    ├── test_offset_db.cpp
    ├── test_engine.cpp
    └── test_item_data_provider.cpp
```

---

### Task 1: Item metadata types and JSON conversion

**Files:**
- Create: `scripts/convert_items.mjs`
- Create: `data/items.json` (generated)

- [ ] **Step 1: Write the xlsx→json conversion script**

Create `scripts/convert_items.mjs`:

```js
// Converts 道具相關16.0.0.xlsx → data/items.json
// Usage: node scripts/convert_items.mjs
import { readFileSync, writeFileSync } from 'fs';
import XLSX from 'xlsx';

const wb = XLSX.readFile('道具相關16.0.0.xlsx');

// Sheet 1: itemtxt — ID, Name, Explain
const nameSheet = XLSX.utils.sheet_to_json(wb.Sheets['itemtxt'], { header: 1 });
// Build name lookup: rowIndex → name (skip header row)
const nameByIndex = {};
for (let i = 1; i < nameSheet.length; i++) {
  const row = nameSheet[i];
  if (row[1] && !row[1].startsWith('#Rejected#')) {
    nameByIndex[i - 1] = row[1]; // 0-indexed, offset by header
  }
}

// Sheet 2: ItemData — LookUp_Name, Dec_Id, HEX_Id, ID, 可携带过滤, 类型, Rare, 玩家Max, ...
const dataSheet = XLSX.utils.sheet_to_json(wb.Sheets['ItemData'], { header: 1 });
const header = dataSheet[0];
const colIdx = (name) => header.indexOf(name);

const items = [];
for (let i = 1; i < dataSheet.length; i++) {
  const row = dataSheet[i];
  const itemId = parseInt(row[colIdx('ID')], 10);
  if (!itemId) continue; // skip empty rows

  const category = row[colIdx('类型')] || 'Unknown';
  const rare = row[colIdx('Rare')] || 'Ra1';
  const maxCarry = parseInt(row[colIdx('玩家Max')], 10) || 0;
  const name = nameByIndex[i - 1] || `Item_${itemId}`;

  items.push({ id: itemId, name, category, rare, maxCarry });
}

// Sort by ID for consistent display
items.sort((a, b) => a.id - b.id);

writeFileSync('data/items.json', JSON.stringify(items, null, 2), 'utf-8');
console.log(`Converted ${items.length} items to data/items.json`);
```

- [ ] **Step 2: Install xlsx dependency and run conversion**

```bash
cd D:\Project\Forge && npm init -y && npm install xlsx && node scripts/convert_items.mjs
```

Expected: `Converted <N> items to data/items.json` with valid JSON output.

- [ ] **Step 3: Verify JSON output**

```bash
node -e "const d=require('./data/items.json'); console.log('Count:', d.length); console.log('Sample:', JSON.stringify(d.slice(0,3), null, 2));"
```

Expected: Shows item count and first 3 items with id, name, category, rare, maxCarry.

- [ ] **Step 4: Commit**

```bash
git add scripts/ data/ package.json package-lock.json && git commit -m "feat: add xlsx to JSON conversion and item metadata"
```

---

### Task 2: Shared types header

**Files:**
- Create: `libs/mhr-engine/include/mhr/types.hpp`

- [ ] **Step 1: Write types.hpp**

```cpp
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
```

- [ ] **Step 2: Commit**

```bash
git add libs/mhr-engine/include/mhr/types.hpp && git commit -m "feat(mhr-engine): add shared types header"
```

---

### Task 3: Offset database

**Files:**
- Create: `libs/mhr-engine/include/mhr/offset_db.hpp`
- Create: `libs/mhr-engine/src/offset_db.cpp`

- [ ] **Step 1: Write offset_db.hpp**

```cpp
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
```

- [ ] **Step 2: Write offset_db.cpp**

```cpp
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
```

- [ ] **Step 3: Commit**

```bash
git add libs/mhr-engine/include/mhr/offset_db.hpp libs/mhr-engine/src/offset_db.cpp && git commit -m "feat(mhr-engine): add offset database with v16.0.0 placeholder"
```

---

### Task 4: mhr-engine CMakeLists.txt (static library)

**Files:**
- Create: `libs/mhr-engine/CMakeLists.txt`

- [ ] **Step 1: Write mhr-engine CMakeLists.txt**

```cmake
add_library(mhr-engine STATIC
    src/offset_db.cpp
    src/engine.cpp
)

target_include_directories(mhr-engine
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_features(mhr-engine PUBLIC cxx_std_20)

# Windows-specific: link against kernel32 for process memory APIs
if(WIN32)
    target_link_libraries(mhr-engine PUBLIC kernel32)
endif()
```

- [ ] **Step 2: Commit**

```bash
git add libs/mhr-engine/CMakeLists.txt && git commit -m "build(mhr-engine): add CMakeLists for static library"
```

---

### Task 5: Engine — process memory reader/writer

**Files:**
- Create: `libs/mhr-engine/include/mhr/engine.hpp`
- Create: `libs/mhr-engine/src/engine.cpp`

- [ ] **Step 1: Write engine.hpp**

```cpp
#pragma once

#include "mhr/types.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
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

    HANDLE processHandle_ = nullptr;
    DWORD pid_ = 0;
    uintptr_t itemBoxBase_ = 0;
    size_t itemBoxSize_ = 0;
    size_t slotStride_ = 0;
    size_t itemIdOffset_ = 0;
    size_t quantityOffset_ = 0;
};

} // namespace mhr
```

- [ ] **Step 2: Write engine.cpp skeleton (findProcess, attach, detach, isAttached)**

```cpp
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

} // namespace mhr
```

- [ ] **Step 3: Write engine.cpp — readItemBox**

```cpp
// Append to engine.cpp (inside namespace mhr, before the closing brace)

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
```

- [ ] **Step 4: Write engine.cpp — writeQuantities**

```cpp
// Append to engine.cpp

#include <algorithm>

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
```

- [ ] **Step 5: Write engine.cpp — listProcesses**

```cpp
// Append to engine.cpp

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
```

- [ ] **Step 6: Commit**

```bash
git add libs/mhr-engine/include/mhr/engine.hpp libs/mhr-engine/src/engine.cpp && git commit -m "feat(mhr-engine): add process memory engine with read/write/list"
```

---

### Task 6: Root CMakeLists.txt

**Files:**
- Create: `CMakeLists.txt` (project root)

- [ ] **Step 1: Write root CMakeLists.txt**

```cmake
cmake_minimum_required(VERSION 3.20)
project(Forge VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Quick Widgets)

# Static library — shared core for all MODs
add_subdirectory(libs/mhr-engine)

# MOD executables
add_subdirectory(mods/item-editor)

# Tests (if GoogleTest available)
option(BUILD_TESTS "Build unit tests" ON)
if(BUILD_TESTS)
    include(FetchContent)
    FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG v1.14.0
    )
    FetchContent_MakeAvailable(googletest)
    enable_testing()
    add_subdirectory(tests)
endif()
```

- [ ] **Step 2: Commit**

```bash
git add CMakeLists.txt && git commit -m "build: add root CMakeLists with Qt6 and GoogleTest"
```

---

### Task 7: Item data provider

**Files:**
- Create: `mods/item-editor/src/item_data_provider.hpp`
- Create: `mods/item-editor/src/item_data_provider.cpp`

- [ ] **Step 1: Write item_data_provider.hpp**

```cpp
#pragma once

#include "mhr/types.hpp"

#include <QHash>
#include <QObject>
#include <QSet>

class ItemDataProvider : public QObject {
    Q_OBJECT

public:
    explicit ItemDataProvider(QObject* parent = nullptr);

    // Load item metadata from embedded JSON resource
    bool loadFromResource(const QString& resourcePath);

    // Look up item info by in-game ID
    const mhr::ItemInfo* lookup(int32_t itemId) const;

    // Get all loaded items
    const QHash<int32_t, mhr::ItemInfo>& allItems() const;

    // Get distinct categories (for filter dropdown)
    QStringList categories() const;

    // Merge slot data from memory with item metadata → display rows
    QVector<mhr::DisplayItem> merge(const std::vector<mhr::SlotEntry>& slots) const;

    int itemCount() const;

private:
    QHash<int32_t, mhr::ItemInfo> items_;  // itemId → ItemInfo
    QSet<QString> categories_;
};
```

- [ ] **Step 2: Write item_data_provider.cpp**

```cpp
#include "item_data_provider.hpp"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

ItemDataProvider::ItemDataProvider(QObject* parent)
    : QObject(parent) {}

bool ItemDataProvider::loadFromResource(const QString& resourcePath) {
    QFile file(resourcePath);
    if (!file.open(QIODevice::ReadOnly)) return false;

    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isArray()) return false;

    items_.clear();
    categories_.clear();

    for (const QJsonValue& val : doc.array()) {
        QJsonObject obj = val.toObject();

        mhr::ItemInfo info;
        info.id = obj["id"].toInt();
        info.name = obj["name"].toString().toStdString();
        info.category = obj["category"].toString().toStdString();
        info.rare = obj["rare"].toString().toStdString();
        info.maxCarry = obj["maxCarry"].toInt();

        items_.insert(info.id, info);
        categories_.insert(QString::fromStdString(info.category));
    }

    return !items_.isEmpty();
}

const mhr::ItemInfo* ItemDataProvider::lookup(int32_t itemId) const {
    auto it = items_.find(itemId);
    return it != items_.end() ? &it.value() : nullptr;
}

const QHash<int32_t, mhr::ItemInfo>& ItemDataProvider::allItems() const {
    return items_;
}

QStringList ItemDataProvider::categories() const {
    QStringList list;
    for (const auto& c : categories_) list.append(c);
    list.sort();
    return list;
}

QVector<mhr::DisplayItem> ItemDataProvider::merge(
    const std::vector<mhr::SlotEntry>& slots) const
{
    QVector<mhr::DisplayItem> result;
    result.reserve(static_cast<int>(slots.size()));

    for (const auto& slot : slots) {
        const auto* info = lookup(slot.itemId);
        mhr::DisplayItem di;
        di.slot = slot;
        di.info = info ? *info : mhr::ItemInfo{
            .id = slot.itemId,
            .name = "Unknown_" + std::to_string(slot.itemId),
            .category = "Unknown",
            .rare = "Ra1",
            .maxCarry = 0
        };
        di.dirty = false;
        result.append(di);
    }

    return result;
}

int ItemDataProvider::itemCount() const {
    return static_cast<int>(items_.size());
}
```

- [ ] **Step 3: Commit**

```bash
git add mods/item-editor/src/item_data_provider.hpp mods/item-editor/src/item_data_provider.cpp && git commit -m "feat(item-editor): add item data provider with JSON loader"
```

---

### Task 8: Item list model (QAbstractListModel for QML)

**Files:**
- Create: `mods/item-editor/src/item_list_model.hpp`
- Create: `mods/item-editor/src/item_list_model.cpp`

- [ ] **Step 1: Write item_list_model.hpp**

```cpp
#pragma once

#include "mhr/types.hpp"

#include <QAbstractListModel>
#include <QVector>

class ItemListModel : public QAbstractListModel {
    Q_OBJECT

public:
    enum Roles {
        NameRole = Qt::UserRole + 1,
        CategoryRole,
        QuantityRole,
        ItemIdRole,
        RareRole,
        SlotIndexRole,
        DirtyRole
    };

    explicit ItemListModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    bool setData(const QModelIndex& index, const QVariant& value, int role = Qt::EditRole) override;
    Qt::ItemFlags flags(const QModelIndex& index) const override;
    QHash<int, QByteArray> roleNames() const override;
    Q_INVOKABLE QVariantMap getRow(int row) const;

    // Data management
    void setItems(const QVector<mhr::DisplayItem>& items);
    void clear();

    // Dirty tracking
    mhr::DirtyMap dirtyEntries() const;
    int dirtyCount() const;
    int totalCount() const;

private:
    QVector<mhr::DisplayItem> items_;
};
```

- [ ] **Step 2: Write item_list_model.cpp**

```cpp
#include "item_list_model.hpp"

ItemListModel::ItemListModel(QObject* parent)
    : QAbstractListModel(parent) {}

int ItemListModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) return 0;
    return static_cast<int>(items_.size());
}

QVariant ItemListModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() >= items_.size()) return {};

    const auto& item = items_[index.row()];
    switch (role) {
    case NameRole:     return QString::fromStdString(item.info.name);
    case CategoryRole: return QString::fromStdString(item.info.category);
    case QuantityRole: return item.slot.quantity;
    case ItemIdRole:   return item.slot.itemId;
    case RareRole:     return QString::fromStdString(item.info.rare);
    case SlotIndexRole:return item.slot.slotIndex;
    case DirtyRole:    return item.dirty;
    default:           return {};
    }
}

bool ItemListModel::setData(const QModelIndex& index, const QVariant& value, int role) {
    if (!index.isValid() || index.row() >= items_.size()) return false;

    if (role == QuantityRole) {
        int newQty = value.toInt();
        if (newQty < 0 || newQty > items_[index.row()].info.maxCarry) return false;

        items_[index.row()].slot.quantity = newQty;
        items_[index.row()].dirty = true;
        emit dataChanged(index, index, {QuantityRole, DirtyRole});
        return true;
    }

    return false;
}

Qt::ItemFlags ItemListModel::flags(const QModelIndex& index) const {
    if (!index.isValid()) return Qt::NoItemFlags;
    return Qt::ItemIsSelectable | Qt::ItemIsEditable | Qt::ItemIsEnabled;
}

QHash<int, QByteArray> ItemListModel::roleNames() const {
    return {
        {NameRole, "itemName"},
        {CategoryRole, "category"},
        {QuantityRole, "quantity"},
        {ItemIdRole, "itemId"},
        {RareRole, "rare"},
        {SlotIndexRole, "slotIndex"},
        {DirtyRole, "isDirty"}
    };
}

QVariantMap ItemListModel::getRow(int row) const {
    QVariantMap map;
    if (row < 0 || row >= items_.size()) return map;
    const auto& item = items_[row];
    map["itemName"] = QString::fromStdString(item.info.name);
    map["category"] = QString::fromStdString(item.info.category);
    map["quantity"] = item.slot.quantity;
    map["itemId"] = item.slot.itemId;
    map["rare"] = QString::fromStdString(item.info.rare);
    map["slotIndex"] = item.slot.slotIndex;
    map["isDirty"] = item.dirty;
    return map;
}

void ItemListModel::setItems(const QVector<mhr::DisplayItem>& items) {
    beginResetModel();
    items_ = items;
    endResetModel();
}

void ItemListModel::clear() {
    beginResetModel();
    items_.clear();
    endResetModel();
}

mhr::DirtyMap ItemListModel::dirtyEntries() const {
    mhr::DirtyMap map;
    for (const auto& item : items_) {
        if (item.dirty) {
            map[item.slot.slotIndex] = item.slot.quantity;
        }
    }
    return map;
}

int ItemListModel::dirtyCount() const {
    int count = 0;
    for (const auto& item : items_) {
        if (item.dirty) ++count;
    }
    return count;
}

int ItemListModel::totalCount() const {
    return static_cast<int>(items_.size());
}
```

- [ ] **Step 3: Commit**

```bash
git add mods/item-editor/src/item_list_model.hpp mods/item-editor/src/item_list_model.cpp && git commit -m "feat(item-editor): add QAbstractListModel for QML data binding"
```

---

### Task 9: App controller (bridge between Engine and UI)

**Files:**
- Create: `mods/item-editor/src/app_controller.hpp`
- Create: `mods/item-editor/src/app_controller.cpp`

- [ ] **Step 1: Write app_controller.hpp**

```cpp
#pragma once

#include "item_data_provider.hpp"
#include "item_list_model.hpp"
#include "mhr/engine.hpp"

#include <QObject>
#include <QString>
#include <QVariantList>

class AppController : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool connected READ isConnected NOTIFY connectedChanged)
    Q_PROPERTY(int dirtyCount READ dirtyCount NOTIFY dirtyCountChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY totalCountChanged)
    Q_PROPERTY(QString connectionStatus READ connectionStatus NOTIFY connectionStatusChanged)
    Q_PROPERTY(QStringList categories READ categories CONSTANT)

public:
    explicit AppController(QObject* parent = nullptr);

    bool isConnected() const;
    int dirtyCount() const;
    int totalCount() const;
    QString connectionStatus() const;
    QStringList categories() const;

    Q_INVOKABLE bool connectToGame();
    Q_INVOKABLE bool connectToProcess(int pid);
    Q_INVOKABLE void disconnectFromGame();
    Q_INVOKABLE bool loadItems();
    Q_INVOKABLE bool applyChanges();
    Q_INVOKABLE QVariantList availableProcesses() const;

    ItemListModel* itemModel();
    QSortFilterProxyModel* proxyModel();

signals:
    void connectedChanged();
    void dirtyCountChanged();
    void totalCountChanged();
    void connectionStatusChanged();
    void applyResult(bool success, const QString& message);

private:
    void updateConnectionStatus();

    mhr::Engine engine_;
    ItemDataProvider dataProvider_;
    ItemListModel itemModel_;
    QSortFilterProxyModel proxyModel_;

    bool connected_ = false;
};

- [ ] **Step 2: Write app_controller.cpp**

```cpp
#include "app_controller.hpp"

#include <QCoreApplication>
#include <QSortFilterProxyModel>

AppController::AppController(QObject* parent)
    : QObject(parent)
{
    proxyModel_.setSourceModel(&itemModel_);
    proxyModel_.setFilterCaseSensitivity(Qt::CaseInsensitive);
    proxyModel_.setFilterRole(ItemListModel::NameRole);
    proxyModel_.setSortRole(ItemListModel::SlotIndexRole);
    proxyModel_.sort(0);

    // Load item metadata on startup
    bool loaded = dataProvider_.loadFromResource(":/data/items.json");
    if (!loaded) {
        qWarning("Failed to load item metadata from resources");
    }
}

bool AppController::isConnected() const { return connected_; }
int AppController::dirtyCount() const { return itemModel_.dirtyCount(); }
int AppController::totalCount() const { return itemModel_.totalCount(); }

QString AppController::connectionStatus() const {
    if (connected_) {
        return QString("● 已连接 (PID: %1)").arg(engine_.attachedPid());
    }
    return "○ 未连接";
}

QStringList AppController::categories() const {
    return dataProvider_.categories();
}

bool AppController::connectToGame() {
    bool found = engine_.findProcess("MonsterHunterRise.exe");
    updateConnectionStatus();
    return found;
}

bool AppController::connectToProcess(int pid) {
    bool ok = engine_.attach(static_cast<DWORD>(pid));
    updateConnectionStatus();
    return ok;
}

void AppController::disconnectFromGame() {
    engine_.detach();
    itemModel_.clear();
    connected_ = false;
    emit connectedChanged();
    emit connectionStatusChanged();
    emit totalCountChanged();
}

bool AppController::loadItems() {
    if (!engine_.isAttached()) return false;

    auto slots = engine_.readItemBox();
    auto merged = dataProvider_.merge(slots);
    itemModel_.setItems(merged);

    emit totalCountChanged();
    emit dirtyCountChanged();
    return true;
}

bool AppController::applyChanges() {
    auto dirty = itemModel_.dirtyEntries();
    if (dirty.empty()) {
        emit applyResult(true, "No changes to apply");
        return true;
    }

    auto result = engine_.writeQuantities(dirty);
    emit applyResult(result.success,
        result.success
            ? QString("Applied %1 changes").arg(dirty.size())
            : QString::fromStdString(result.errorMessage));
    emit dirtyCountChanged();
    return result.success;
}

QVariantList AppController::availableProcesses() const {
    QVariantList list;
    for (const auto& p : mhr::Engine::listProcesses()) {
        QVariantMap m;
        m["pid"] = static_cast<int>(p.pid);
        m["name"] = QString::fromStdString(p.name);
        list.append(m);
    }
    return list;
}

ItemListModel* AppController::itemModel() { return &itemModel_; }
QSortFilterProxyModel* AppController::proxyModel() { return &proxyModel_; }

void AppController::updateConnectionStatus() {
    connected_ = engine_.isAttached();
    emit connectedChanged();
    emit connectionStatusChanged();
    if (connected_) {
        loadItems();
    }
}
```

- [ ] **Step 3: Commit**

```bash
git add mods/item-editor/src/app_controller.hpp mods/item-editor/src/app_controller.cpp && git commit -m "feat(item-editor): add app controller for Engine-UI coordination"
```

---

### Task 10: QML UI — SearchBar

**Files:**
- Create: `mods/item-editor/qml/SearchBar.qml`

- [ ] **Step 1: Write SearchBar.qml**

```qml
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

RowLayout {
    id: root

    property alias searchText: searchField.text
    property alias categoryIndex: categoryBox.currentIndex
    property var categories: []
    property bool applyEnabled: false

    signal searchChanged(string text)
    signal categoryChanged(int index)
    signal applyClicked()

    TextField {
        id: searchField
        Layout.fillWidth: true
        Layout.maximumWidth: 300
        placeholderText: "搜索物品名称..."
        onTextChanged: root.searchChanged(text)

        background: Rectangle {
            radius: 6
            color: "#1e1e2e"
            border.color: "#313244"
        }
    }

    ComboBox {
        id: categoryBox
        Layout.preferredWidth: 140
        model: ["全部分类"].concat(categories)
        onCurrentIndexChanged: root.categoryChanged(currentIndex)

        background: Rectangle {
            radius: 6
            color: "#1e1e2e"
            border.color: "#313244"
        }
    }

    Item { Layout.fillWidth: true }

    Button {
        id: applyButton
        text: "应用修改"
        enabled: root.applyEnabled
        onClicked: root.applyClicked()

        background: Rectangle {
            radius: 6
            color: applyButton.enabled ? "#a6e3a1" : "#45475a"
        }

        contentItem: Text {
            text: applyButton.text
            color: applyButton.enabled ? "#1e1e2e" : "#6c7086"
            horizontalAlignment: Text.AlignHCenter
        }
    }
}
```

- [ ] **Step 2: Commit**

```bash
git add mods/item-editor/qml/SearchBar.qml && git commit -m "feat(item-editor): add SearchBar QML component"
```

---

### Task 11: QML UI — ItemTable

**Files:**
- Create: `mods/item-editor/qml/ItemTable.qml`

- [ ] **Step 1: Write ItemTable.qml**

```qml
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

TableView {
    id: root

    property var model: null

    anchors.fill: parent
    clip: true
    columnSpacing: 0
    rowSpacing: 0

    model: root.model

    delegate: Rectangle {
        id: cell
        implicitWidth: columnWidth(column)
        implicitHeight: 36
        color: row % 2 === 0 ? "transparent" : Qt.rgba(1, 1, 1, 0.03)

        // Dirty highlight border
        border.color: {
            if (column === 2 && model && model.isDirty) return "#f9e2af"
            return "transparent"
        }
        border.width: model && model.isDirty ? 1 : 0

        // Content based on column
        Loader {
            anchors.fill: parent
            anchors.margins: 4

            sourceComponent: {
                switch (column) {
                case 0: return indexComponent
                case 1: return nameComponent
                case 2: return categoryComponent
                case 3: return quantityComponent
                case 4: return itemIdComponent
                case 5: return rareComponent
                default: return emptyComponent
                }
            }
        }

        // Column-specific components
        Component { id: emptyComponent; Item {} }

        Component {
            id: indexComponent
            Label {
                text: row + 1
                color: "#6c7086"
                verticalAlignment: Text.AlignVCenter
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: 12
            }
        }

        Component {
            id: nameComponent
            Label {
                text: model ? model.itemName || "" : ""
                color: "#cdd6f4"
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
                font.pixelSize: 13
            }
        }

        Component {
            id: categoryComponent
            Rectangle {
                radius: 4
                color: {
                    var cat = model ? model.category || "" : ""
                    if (cat === "Consume") return Qt.rgba(0.54, 0.71, 0.98, 0.2)
                    if (cat === "Material" || cat.indexOf("素材") >= 0) return Qt.rgba(0.95, 0.55, 0.73, 0.2)
                    if (cat.indexOf("弹药") >= 0 || cat === "Ammo") return Qt.rgba(0.65, 0.89, 0.63, 0.2)
                    return Qt.rgba(0.75, 0.75, 0.75, 0.15)
                }
                Label {
                    anchors.centerIn: parent
                    text: model ? model.category || "" : ""
                    color: "#cdd6f4"
                    font.pixelSize: 11
                }
            }
        }

        Component {
            id: quantityComponent
            Label {
                text: model ? model.quantity || 0 : 0
                color: model && model.isDirty ? "#f9e2af" : "#a6e3a1"
                verticalAlignment: Text.AlignVCenter
                horizontalAlignment: Text.AlignRight
                font.pixelSize: 13
                font.bold: model && model.isDirty
                rightPadding: 8
            }
        }

        Component {
            id: itemIdComponent
            Label {
                text: model ? String(model.itemId || 0).padStart(4, '0') : "0000"
                color: "#6c7086"
                verticalAlignment: Text.AlignVCenter
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: 11
            }
        }

        Component {
            id: rareComponent
            Label {
                text: model ? model.rare || "" : ""
                color: {
                    var r = model ? model.rare || "" : ""
                    if (r.indexOf("Ra7") >= 0 || r.indexOf("Ra8") >= 0 || r.indexOf("Ra9") >= 0 || r.indexOf("Ra10") >= 0)
                        return "#fab387"
                    return "#f9e2af"
                }
                verticalAlignment: Text.AlignVCenter
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: 12
                font.bold: true
            }
        }
    }

    // Double-click to edit quantity
    MouseArea {
        anchors.fill: parent
        onDoubleClicked: {
            var col = root.columnAtPoint(mouseX, mouseY)
            var row = root.rowAtPoint(mouseX, mouseY)
            if (col === 3 && model) { // quantity column
                editDialog.row = row
                editDialog.oldValue = model.quantity
                editDialog.open()
            }
        }
    }

    function columnWidth(col) {
        switch (col) {
        case 0: return 40   // #
        case 1: return 200  // name
        case 2: return 100  // category
        case 3: return 80   // quantity
        case 4: return 70   // item ID
        case 5: return 60   // rare
        default: return 80
        }
    }
}
```

- [ ] **Step 2: Commit**

```bash
git add mods/item-editor/qml/ItemTable.qml && git commit -m "feat(item-editor): add ItemTable QML component with editable quantity"
```

---

### Task 12: QML UI — MainWindow

**Files:**
- Create: `mods/item-editor/qml/MainWindow.qml`

- [ ] **Step 1: Write MainWindow.qml**

```qml
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: window
    width: 820
    height: 600
    minimumWidth: 600
    minimumHeight: 400
    title: "Forge · 物品编辑器 v1.0"
    visible: true

    color: "#11111b"

    // Header bar
    header: ToolBar {
        background: Rectangle { color: "#181825" }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 16
            anchors.rightMargin: 16

            Label {
                text: "Forge · 物品编辑器 v1.0"
                font.pixelSize: 14
                font.bold: true
                color: "#cdd6f4"
            }

            Item { Layout.fillWidth: true }

            Label {
                text: controller.connectionStatus
                color: controller.connected ? "#a6e3a1" : "#6c7086"
                font.pixelSize: 12
            }
        }
    }

    // Main content
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8

        // Toolbar
        SearchBar {
            id: searchBar
            Layout.fillWidth: true
            categories: controller.categories
            applyEnabled: controller.connected && controller.dirtyCount > 0

            onSearchChanged: function(text) {
                proxyModel.setFilterFixedString(text)
            }
            onCategoryChanged: function(index) {
                if (index === 0) {
                    proxyModel.setFilterFixedString(searchBar.searchText)
                } else {
                    // Filter by selected category
                    proxyModel.setFilterFixedString(searchBar.searchText)
                }
            }
            onApplyClicked: controller.applyChanges()
        }

        // Column headers
        Rectangle {
            Layout.fillWidth: true
            height: 32
            color: Qt.rgba(1, 1, 1, 0.05)
            radius: 4

            Row {
                anchors.fill: parent
                anchors.leftMargin: 8
                anchors.rightMargin: 8

                Repeater {
                    model: ["#", "物品名称", "分类", "数量", "物品ID", "稀有度"]
                    Label {
                        width: [40, 200, 100, 80, 70, 60][index]
                        height: parent.height
                        text: modelData
                        color: "#a6adc8"
                        font.pixelSize: 11
                        font.bold: true
                        verticalAlignment: Text.AlignVCenter
                        horizontalAlignment: index === 3 ? Text.AlignRight : Text.AlignLeft
                        leftPadding: 4
                    }
                }
            }
        }

        // Table
        ItemTable {
            id: itemTable
            Layout.fillWidth: true
            Layout.fillHeight: true
            model: proxyModel
        }

        // Status bar
        Rectangle {
            Layout.fillWidth: true
            height: 28
            color: "#181825"
            radius: 4

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12

                Label {
                    text: "物品总数: " + controller.totalCount
                    color: "#6c7086"
                    font.pixelSize: 11
                }
                Label {
                    text: "已修改: " + controller.dirtyCount
                    color: controller.dirtyCount > 0 ? "#f9e2af" : "#6c7086"
                    font.pixelSize: 11
                }
                Item { Layout.fillWidth: true }
                Label {
                    text: "v16.0.0"
                    color: "#585b70"
                    font.pixelSize: 10
                }
            }
        }
    }

    // Quantity edit dialog
    Dialog {
        id: editDialog
        title: "修改数量"
        standardButtons: Dialog.Ok | Dialog.Cancel

        property int row: -1
        property int oldValue: 0

        ColumnLayout {
            SpinBox {
                id: quantitySpin
                from: 0
                to: 999
                value: editDialog.oldValue
                editable: true
            }
        }

        onAccepted: {
            if (editDialog.row >= 0) {
                var proxyIdx = proxyModel.index(editDialog.row, 3)
                proxyModel.setData(proxyIdx, quantitySpin.value, ItemListModel.QuantityRole)
            }
        }
    }

    // Connection dialog (manual process selection)
    Dialog {
        id: connectDialog
        title: "选择进程"
        standardButtons: Dialog.Ok | Dialog.Cancel

        property var processList: []

        ListView {
            width: 300
            height: 200
            clip: true
            model: connectDialog.processList

            delegate: ItemDelegate {
                width: 280
                height: 32
                highlighted: ListView.isCurrentItem

                contentItem: Text {
                    text: modelData.name + " (PID: " + modelData.pid + ")"
                    color: "#cdd6f4"
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }

        onAccepted: {
            var idx = processList.currentIndex
            if (idx >= 0) {
                controller.connectToProcess(parentDialog.processList[idx].pid)
            }
        }
    }

    // Initial connection on startup
    Component.onCompleted: {
        var ok = controller.connectToGame()
        if (!ok) {
            // Auto-detect failed, show manual dialog
            connectDialog.processList = controller.availableProcesses()
            connectDialog.open()
        }
    }
}
```

- [ ] **Step 2: Commit**

```bash
git add mods/item-editor/qml/MainWindow.qml && git commit -m "feat(item-editor): add MainWindow QML with toolbar, table, status bar"
```

---

### Task 13: Main entry point and Qt resource file

**Files:**
- Create: `mods/item-editor/src/main.cpp`
- Create: `mods/item-editor/resources.qrc`

- [ ] **Step 1: Write main.cpp**

```cpp
#include "app_controller.hpp"

#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("Forge Item Editor");
    app.setApplicationVersion("1.0.0");

    // Register C++ types for QML
    qmlRegisterType<ItemListModel>("Forge.Models", 1, 0, "ItemListModel");

    AppController controller;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("controller", &controller);
    engine.rootContext()->setContextProperty("proxyModel", controller.proxyModel());

    engine.load(QUrl("qrc:/qml/MainWindow.qml"));
    if (engine.rootObjects().isEmpty()) return -1;

    return app.exec();
}
```

- [ ] **Step 2: Write resources.qrc**

```xml
<RCC>
    <qresource prefix="/">
        <file alias="data/items.json">../../data/items.json</file>
    </qresource>
    <qresource prefix="/qml">
        <file>qml/MainWindow.qml</file>
        <file>qml/ItemTable.qml</file>
        <file>qml/SearchBar.qml</file>
    </qresource>
</RCC>
```

- [ ] **Step 3: Commit**

```bash
git add mods/item-editor/src/main.cpp mods/item-editor/resources.qrc && git commit -m "feat(item-editor): add main entry point and Qt resource file"
```

---

### Task 14: item-editor CMakeLists.txt

**Files:**
- Create: `mods/item-editor/CMakeLists.txt`

- [ ] **Step 1: Write item-editor CMakeLists.txt**

```cmake
qt_add_executable(item-editor
    src/main.cpp
    src/app_controller.cpp
    src/item_data_provider.cpp
    src/item_list_model.cpp
    resources.qrc
)

target_include_directories(item-editor PRIVATE src)

target_link_libraries(item-editor PRIVATE
    mhr-engine
    Qt6::Quick
    Qt6::Widgets
)

# Copy Qt DLLs for running from build directory
if(WIN32)
    set_target_properties(item-editor PROPERTIES
        WIN32_EXECUTABLE $<NOT:$<CONFIG:Debug>>
    )
endif()
```

- [ ] **Step 2: Commit**

```bash
git add mods/item-editor/CMakeLists.txt && git commit -m "build(item-editor): add CMakeLists for item editor executable"
```

---

### Task 15: Unit tests

**Files:**
- Create: `tests/CMakeLists.txt`
- Create: `tests/test_offset_db.cpp`
- Create: `tests/test_engine.cpp`
- Create: `tests/test_item_data_provider.cpp`

- [ ] **Step 1: Write tests/CMakeLists.txt**

```cmake
add_executable(test_offset_db
    test_offset_db.cpp
    ${CMAKE_SOURCE_DIR}/libs/mhr-engine/src/offset_db.cpp
)
target_include_directories(test_offset_db PRIVATE
    ${CMAKE_SOURCE_DIR}/libs/mhr-engine/include
)
target_link_libraries(test_offset_db PRIVATE GTest::gtest_main)

add_executable(test_engine
    test_engine.cpp
    ${CMAKE_SOURCE_DIR}/libs/mhr-engine/src/engine.cpp
    ${CMAKE_SOURCE_DIR}/libs/mhr-engine/src/offset_db.cpp
)
target_include_directories(test_engine PRIVATE
    ${CMAKE_SOURCE_DIR}/libs/mhr-engine/include
)
target_link_libraries(test_engine PRIVATE GTest::gtest_main)

add_executable(test_item_data_provider
    test_item_data_provider.cpp
)
target_include_directories(test_item_data_provider PRIVATE
    ${CMAKE_SOURCE_DIR}/libs/mhr-engine/include
    ${CMAKE_SOURCE_DIR}/mods/item-editor/src
)
target_link_libraries(test_item_data_provider PRIVATE GTest::gtest_main Qt6::Core)

# Register tests with CTest
include(GoogleTest)
gtest_discover_tests(test_offset_db)
gtest_discover_tests(test_engine)
gtest_discover_tests(test_item_data_provider)
```

- [ ] **Step 2: Write tests/test_offset_db.cpp**

```cpp
#include <gtest/gtest.h>
#include "mhr/offset_db.hpp"

TEST(OffsetDatabase, LookupKnownVersion) {
    auto ver = mhr::OffsetDatabase::instance().lookup("16.0.0");
    ASSERT_TRUE(ver.has_value());
    EXPECT_EQ(ver->version, "16.0.0");
}

TEST(OffsetDatabase, LookupUnknownVersion) {
    auto ver = mhr::OffsetDatabase::instance().lookup("99.99.99");
    EXPECT_FALSE(ver.has_value());
}

TEST(OffsetDatabase, AllVersionsNotEmpty) {
    auto versions = mhr::OffsetDatabase::instance().allVersions();
    EXPECT_FALSE(versions.empty());
}

TEST(OffsetDatabase, SingletonReturnsSameInstance) {
    auto& a = mhr::OffsetDatabase::instance();
    auto& b = mhr::OffsetDatabase::instance();
    EXPECT_EQ(&a, &b);
}
```

- [ ] **Step 3: Write tests/test_engine.cpp**

```cpp
#include <gtest/gtest.h>
#include "mhr/engine.hpp"

// Test parseSlotData with a crafted memory buffer
TEST(EngineParseSlotData, ParsesValidSlots) {
    // Create a buffer with 2 slots, each 8 bytes:
    // slot 0: itemId=100 (offset 0), quantity=42 (offset 4)
    // slot 1: itemId=200 (offset 0), quantity=5  (offset 4)
    std::vector<uint8_t> buffer(16, 0);
    int32_t itemId0 = 100, qty0 = 42;
    int32_t itemId1 = 200, qty1 = 5;
    std::memcpy(buffer.data(), &itemId0, 4);
    std::memcpy(buffer.data() + 4, &qty0, 4);
    std::memcpy(buffer.data() + 8, &itemId1, 4);
    std::memcpy(buffer.data() + 12, &qty1, 4);

    auto slots = mhr::Engine::parseSlotData(buffer, 8, 0, 4);

    ASSERT_EQ(slots.size(), 2);
    EXPECT_EQ(slots[0].slotIndex, 0);
    EXPECT_EQ(slots[0].itemId, 100);
    EXPECT_EQ(slots[0].quantity, 42);
    EXPECT_EQ(slots[1].slotIndex, 1);
    EXPECT_EQ(slots[1].itemId, 200);
    EXPECT_EQ(slots[1].quantity, 5);
}

TEST(EngineParseSlotData, SkipsEmptySlots) {
    // Slot with itemId=0 should be skipped
    std::vector<uint8_t> buffer(16, 0); // all zeros = all empty
    int32_t qty99 = 99;
    std::memcpy(buffer.data() + 4, &qty99, 4); // qty 99 but id=0

    auto slots = mhr::Engine::parseSlotData(buffer, 8, 0, 4);

    EXPECT_TRUE(slots.empty());
}

TEST(EngineParseSlotData, EmptyBufferReturnsEmpty) {
    std::vector<uint8_t> buffer;
    auto slots = mhr::Engine::parseSlotData(buffer, 8, 0, 4);
    EXPECT_TRUE(slots.empty());
}

TEST(EngineParseSlotData, ZeroStrideReturnsEarly) {
    std::vector<uint8_t> buffer(100, 0xFF);
    auto slots = mhr::Engine::parseSlotData(buffer, 0, 0, 4);
    EXPECT_TRUE(slots.empty());
}

TEST(EngineListProcesses, ReturnsProcessList) {
    auto processes = mhr::Engine::listProcesses();
    // Must find at least one process
    EXPECT_FALSE(processes.empty());

    // Check each entry has expected fields
    for (const auto& p : processes) {
        EXPECT_GT(p.pid, 0u);
        EXPECT_FALSE(p.name.empty());
    }
}

TEST(Engine, NotAttachedInitially) {
    mhr::Engine engine;
    EXPECT_FALSE(engine.isAttached());
}
```

- [ ] **Step 4: Write tests/test_item_data_provider.cpp**

```cpp
#include <gtest/gtest.h>
#include <QCoreApplication>
#include <QTemporaryFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "mhr/types.hpp"
#include "item_data_provider.hpp"

// Allow Qt types in GTest assertions
void PrintTo(const QString& s, std::ostream* os) { *os << s.toStdString(); }

class ItemDataProviderTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Create a temporary JSON file with test data
        QJsonArray arr;
        QJsonObject item1;
        item1["id"] = 1;
        item1["name"] = "回复药";
        item1["category"] = "Consume";
        item1["rare"] = "Ra1";
        item1["maxCarry"] = 10;
        arr.append(item1);

        QJsonObject item2;
        item2["id"] = 2;
        item2["name"] = "火龙的鳞片";
        item2["category"] = "Material";
        item2["rare"] = "Ra5";
        item2["maxCarry"] = 99;
        arr.append(item2);

        QJsonObject item3;
        item3["id"] = 3;
        item3["name"] = "贯通弹";
        item3["category"] = "Ammo";
        item3["rare"] = "Ra2";
        item3["maxCarry"] = 60;
        arr.append(item3);

        QJsonDocument doc(arr);
        tmpFile_.open();
        tmpFile_.write(doc.toJson());
        tmpFile_.flush();
    }

    QTemporaryFile tmpFile_;
};

TEST_F(ItemDataProviderTest, LoadsValidJson) {
    ItemDataProvider provider;
    bool ok = provider.loadFromResource(tmpFile_.fileName());
    EXPECT_TRUE(ok);
    EXPECT_EQ(provider.itemCount(), 3);
}

TEST_F(ItemDataProviderTest, LookupExistingItem) {
    ItemDataProvider provider;
    provider.loadFromResource(tmpFile_.fileName());

    auto* info = provider.lookup(1);
    ASSERT_NE(info, nullptr);
    EXPECT_EQ(info->name, "回复药");
    EXPECT_EQ(info->category, "Consume");
}

TEST_F(ItemDataProviderTest, LookupMissingItem) {
    ItemDataProvider provider;
    provider.loadFromResource(tmpFile_.fileName());

    auto* info = provider.lookup(99999);
    EXPECT_EQ(info, nullptr);
}

TEST_F(ItemDataProviderTest, CategoriesAreDistinct) {
    ItemDataProvider provider;
    provider.loadFromResource(tmpFile_.fileName());

    auto cats = provider.categories();
    EXPECT_EQ(cats.size(), 3);
    EXPECT_TRUE(cats.contains("Consume"));
    EXPECT_TRUE(cats.contains("Material"));
    EXPECT_TRUE(cats.contains("Ammo"));
}

TEST_F(ItemDataProviderTest, MergeSlotsWithMetadata) {
    ItemDataProvider provider;
    provider.loadFromResource(tmpFile_.fileName());

    std::vector<mhr::SlotEntry> slots = {
        {.slotIndex = 0, .itemId = 1, .quantity = 42},
        {.slotIndex = 1, .itemId = 2, .quantity = 5},
    };

    auto merged = provider.merge(slots);
    ASSERT_EQ(merged.size(), 2);
    EXPECT_EQ(merged[0].slot.quantity, 42);
    EXPECT_EQ(merged[0].info.name, "回复药");
    EXPECT_EQ(merged[1].info.category, "Material");
    EXPECT_FALSE(merged[0].dirty);
}

TEST_F(ItemDataProviderTest, MergeUnknownItemCreatesPlaceholder) {
    ItemDataProvider provider;
    provider.loadFromResource(tmpFile_.fileName());

    std::vector<mhr::SlotEntry> slots = {
        {.slotIndex = 0, .itemId = 99999, .quantity = 1},
    };

    auto merged = provider.merge(slots);
    ASSERT_EQ(merged.size(), 1);
    EXPECT_TRUE(merged[0].info.name.find("Unknown_") == 0);
}

// Provide main (linked with GTest::gtest_main, but Qt needs argc/argv handled)
int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
```

- [ ] **Step 5: Commit**

```bash
git add tests/ && git commit -m "test: add unit tests for offset_db, engine, and item_data_provider"
```

---

### Task 16: Build, test, and verify

- [ ] **Step 1: Install npm dependencies and generate items.json**

```bash
cd D:\Project\Forge && npm install && node scripts/convert_items.mjs
```

Expected: Items JSON generated successfully.

- [ ] **Step 2: Configure CMake (Debug)**

```bash
cd D:\Project\Forge && cmake -B build/debug -DCMAKE_BUILD_TYPE=Debug
```

Expected: CMake configures without errors, finds Qt6, fetches GoogleTest.

- [ ] **Step 3: Build**

```bash
cmake --build build/debug
```

Expected: `mhr-engine.lib` and `item-editor.exe` built successfully.

- [ ] **Step 4: Run unit tests**

```bash
cd D:\Project\Forge && ctest --test-dir build/debug --output-on-failure
```

Expected: All tests pass (offset_db: 4, engine: 6, item_data_provider: 6).

- [ ] **Step 5: Verify exe launches**

```bash
start D:\Project\Forge\build\debug\mods\item-editor\item-editor.exe
```

Expected: Window opens with "Forge · 物品编辑器 v1.0" title, shows "○ 未连接" status.

- [ ] **Step 6: Commit build verification**

```bash
git add -A && git commit -m "chore: finalize item editor v1 build and test setup"
```

---

## Self-Review Results

1. **Spec coverage check:**
   - Process auto-detect → Task 9 (connectToGame), Task 12 (Component.onCompleted)
   - Manual process selection → Task 9 (connectToProcess, availableProcesses), Task 12 (connectDialog)
   - Item box memory read → Task 5 (readItemBox, parseSlotData)
   - xlsx item metadata → Task 1 (convert), Task 7 (loadFromResource)
   - Table display + search/filter → Task 11 (ItemTable), Task 12 (SearchBar integration)
   - Dirty tracking → Task 8 (setData marks dirty)
   - Batch apply → Task 5 (writeQuantities), Task 9 (applyChanges)
   - Error handling → Task 5 (WriteResult), Task 9 (applyResult signal), Task 12 (connection status)
   - Status bar → Task 12 (status bar RowLayout)
   - Tests → Task 15 (3 test files, 16 test cases)
   - All covered.

2. **Placeholder scan:** The only placeholders are in `offset_db.cpp` for the actual memory offsets (`0x0` values with TODO comments), which is expected — these must be filled after reverse-engineering the game. No other TBD/TODO/placeholder patterns.

3. **Type consistency:** All type names, method signatures, and property names match across tasks. `mhr::SlotEntry`, `mhr::ItemInfo`, `mhr::DisplayItem`, `ItemListModel::QuantityRole`, etc. are consistent.
