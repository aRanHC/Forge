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
