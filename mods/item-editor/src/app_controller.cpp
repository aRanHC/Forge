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
