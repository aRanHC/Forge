# 可视化物品编辑器 v1 — 设计文档

## 概述

基于 C++/Qt 6 QML 的独立 .exe 工具，读取怪物猎人崛起（MHR Steam v16.0.0）进程内存中的道具箱数据，可视化展示物品信息并支持批量修改数量。

**项目类型**: MHR MOD 项目 (`Forge`) 的第一个 MOD，后续 MOD 共享 `mhr-engine` 静态库。

## 技术栈

| 项 | 选择 |
|---|---|
| 语言 | C++20 |
| UI 框架 | Qt 6 QML (声明式) |
| 构建 | CMake 3.20+ |
| 测试 | GoogleTest |
| 平台 | Windows (Steam) |

## 架构

```
Forge/
├── CMakeLists.txt                 # 根构建文件
├── libs/mhr-engine/               # 静态库
│   ├── CMakeLists.txt
│   ├── include/mhr/
│   │   ├── engine.hpp             # 进程挂载/读写
│   │   ├── types.hpp              # 数据结构定义
│   │   └── offset_db.hpp          # 版本→偏移量映射
│   └── src/
│       ├── engine.cpp
│       └── offset_db.cpp
├── mods/item-editor/              # MOD 1: 可视化物品编辑器
│   ├── CMakeLists.txt
│   ├── src/
│   │   ├── main.cpp               # QApplication 入口
│   │   ├── app_controller.cpp     # 协调器: Engine ↔ UI
│   │   └── item_data_provider.cpp # xlsx 解析 + 数据合并
│   ├── qml/
│   │   ├── MainWindow.qml         # 主窗口框架
│   │   ├── ItemTable.qml          # 物品表格
│   │   └── SearchBar.qml          # 搜索/筛选组件
│   └── resources.qrc              # 嵌入道具數據.xlsx
└── mods/<future-mod>/             # 未来 MOD, 同样链接 mhr-engine
```

### 设计原则

- **静态链接**: mhr-engine 编译为 `.lib`，每个 MOD 静态链接，无运行时依赖
- **MOD 解耦**: MOD 之间完全独立，单向依赖 mhr-engine
- **xlsx 嵌入**: 物品元数据作为 Qt 资源(.qrc) 嵌入 exe

## 数据流

```
1. 启动
   AppController::startup()
   ├── QResource → ItemDataProvider::loadXlsx()
   │   → QHash<int, ItemInfo> (itemId → 名称/分类/稀有度)
   └── Engine::findProcess("MonsterHunterRise.exe")
       → 找到: Engine::attach(pid)
       → 未找到: 弹出进程选择界面

2. 读取
   AppController::loadItems()
   ├── Engine::readItemBox() → vector<SlotEntry> (slotIndex, itemId, quantity)
   └── ItemDataProvider::merge()
       → QAbstractListModel (暴露给 QML TableView)

3. 展示 & 编辑
   QML TableView ↔ QSortFilterProxyModel
   ├── 搜索框 → 名称模糊过滤
   ├── 分类下拉 → 类型精确过滤
   └── 数量列 → 双击编辑, 修改即标记 dirty

4. 保存
   用户点击「应用修改」
   → AppController::applyChanges()
   → dirty entries → Engine::writeQuantities(map<slotIndex, newQuantity>)
   → 结果: 成功(绿色提示) / 失败(红色提示 + 条目高亮)
```

## mhr-engine API

```cpp
// include/mhr/engine.hpp
class Engine {
public:
    struct ProcessInfo { DWORD pid; std::string name; std::string title; };

    bool findProcess(const std::string& name);
    bool attach(DWORD pid);
    void detach();
    bool isAttached() const;

    std::vector<SlotEntry> readItemBox();
    WriteResult writeQuantities(const std::map<int, int>& changes);
    static std::vector<ProcessInfo> listProcesses();
};

// include/mhr/types.hpp
struct SlotEntry {
    int slotIndex;  // 道具箱槽位
    int itemId;     // 物品 ID
    int quantity;   // 当前数量
};

struct ItemInfo {
    int id;
    std::string name;
    std::string category;  // 消耗品 / 素材 / 弹药·瓶 / 装饰品 ...
    std::string rare;      // Ra1 ~ Ra10
    int maxCarry;          // 玩家最大持有数
};

struct WriteResult {
    bool success;
    std::vector<int> failedSlots;
    std::string errorMessage;
};
```

## UI 布局

```
┌─────────────────────────────────────────────┐
│ Forge · 物品编辑器 v1.0          ● 已连接    │  ← 标题栏
├─────────────────────────────────────────────┤
│ 🔍 搜索...  │ [全部分类 ▼]  │  [应用修改]   │  ← 工具栏
├────┬──────────┬──────┬──────┬───────┬───────┤
│ #  │ 物品名称 │ 分类 │ 数量 │ 物品ID│ 稀有度│  ← 表头
├────┼──────────┼──────┼──────┼───────┼───────┤
│ 1  │ 回复药   │消耗品│  42  │  0001 │  Ra1  │  ← 未修改
│ 2  │ 回复药 G │消耗品│ [23] │  0002 │  Ra2  │  ← dirty(高亮边框)
│ 3  │ 苦无     │弹药  │  99  │  0201 │  Ra1  │
│ .. │ ...      │..    │  ..  │  ..   │  ..   │
├────┴──────────┴──────┴──────┴───────┴───────┤
│ 物品总数: 2,016 · 已修改: 1 · PID: 12345    │  ← 状态栏
└─────────────────────────────────────────────┘
```

## 交互流程

1. 双击数量单元格 → 进入编辑模式 (SpinBox)
2. 修改值 → 单元格边框变色标记 dirty
3. 继续编辑 → 累积修改列表
4. 点击「应用修改」→ 批量写入所有 dirty 条目到游戏内存
5. 结果反馈 → 状态栏 + 失败条目红色高亮

## 错误处理

| 场景 | 处理 |
|------|------|
| 游戏未运行 (自动检测失败) | 弹出进程列表，用户手动选择 |
| 进程权限不足 | 提示"请以管理员身份运行" |
| 内存写入部分失败 | 成功条目正常更新，失败条目红色高亮 + 错误信息 |
| 游戏关闭后编辑 | 状态栏显示"未连接"，禁用「应用修改」 |
| 偏移量版本不匹配 | OffsetDB 多版本查找，无匹配则报错提示 |

### v1 不处理的场景

- 游戏更新导致所有偏移失效（需手动更新 offset_db.cpp）
- 同时运行多个 MHR 实例（取检测到的第一个）
- 反作弊系统主动拦截（提示但不绕过）

## 测试策略

| 类型 | 方法 | 范围 |
|------|------|------|
| 单元测试 | GoogleTest + 示例字节缓冲区 | Engine::parseSlotData(), ItemDataProvider::merge(), OffsetDB::lookup() |
| 集成测试 | PowerShell 脚本启动 exe 检查进程启动/窗口创建/正常退出 | 构建产物验证 |
| 手动验证 | 开启 MHR 游戏实测 | 进程检测、数据加载、修改应用、重启确认持久化 |

## 构建

```bash
# Debug (控制台 + 日志)
cmake -B build/debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build/debug

# Release (纯 GUI, windeployqt 打包)
cmake -B build/release -DCMAKE_BUILD_TYPE=Release
cmake --build build/release
```

## v1 功能清单

- [x] 自动检测 MonsterHunterRise.exe + 手动选择回退
- [x] 读取道具箱内存数据
- [x] 加载 xlsx 物品元数据 (名称/分类/ID/稀有度)
- [x] 表格展示 + 搜索框 + 分类筛选
- [x] 双击编辑数量，dirty 标记
- [x] 「应用修改」批量写入已修改条目
- [x] 错误处理 (进程/权限/写入)
- [x] 状态栏 (连接状态/物品总数/修改计数)
