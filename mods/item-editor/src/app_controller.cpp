#include "app_controller.hpp"

#include <QCoreApplication>
#include <QDebug>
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
    cachedIds_ = dataProvider_.allIds();
}

bool AppController::isConnected() const { return connected_; }
bool AppController::isScanning() const { return scanning_; }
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
    scanning_ = false;
    emit connectedChanged();
    emit connectionStatusChanged();
    emit totalCountChanged();
    emit scanningChanged();
}

bool AppController::loadItems() {
    if (!engine_.isAttached()) return false;

    auto slotEntries = engine_.readItemBox();
    qDebug() << "loadItems() slots from memory:" << slotEntries.size();
    if (!slotEntries.empty()) {
        qDebug() << "  first slot index:" << slotEntries[0].slotIndex
                 << "itemId:" << slotEntries[0].itemId
                 << "qty:" << slotEntries[0].quantity;
    }

    auto merged = dataProvider_.merge(slotEntries);
    qDebug() << "loadItems() merged:" << merged.size();
    if (!merged.isEmpty()) {
        qDebug() << "  first display item name:"
                 << QString::fromStdString(merged[0].info.name);
    }

    itemModel_.setItems(merged);
    qDebug() << "loadItems() model rowCount:" << itemModel_.totalCount();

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
        performScan();
    }
}

void AppController::performScan() {
    scanning_ = true;
    emit scanningChanged();

    mhr::ScanConfig cfg;
    cfg.knownIds = cachedIds_;
    cfg.minMatches = 6;
    cfg.maxSlots = 600;

    bool found = engine_.scanItemBox(cfg);

    scanning_ = false;
    emit scanningChanged();

    if (found) {
        qDebug() << "Item box found at" << Qt::hex << (quintptr)engine_.readItemBox().size() << "slots loaded";
        loadItems();
    } else {
        qWarning() << "Item box scan failed — no matching item pattern found";
        emit applyResult(false, "无法定位物品箱：内存中未找到匹配的物品模式。请确保游戏已加载存档且物品箱不为空。");
    }
}
