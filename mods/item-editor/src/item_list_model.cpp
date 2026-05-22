#include "item_list_model.hpp"

#include <QDebug>

ItemListModel::ItemListModel(QObject* parent)
    : QAbstractListModel(parent) {}

int ItemListModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) return 0;
    int count = static_cast<int>(items_.size());
    return count;
}

QVariant ItemListModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() >= items_.size()) {
        qDebug() << "data() REJECTED: row" << index.row() << "valid" << index.isValid()
                 << "total" << items_.size();
        return {};
    }

    const auto& item = items_[index.row()];
    QVariant result;
    switch (role) {
    case NameRole:     result = QString::fromStdString(item.info.name); break;
    case CategoryRole: result = QString::fromStdString(item.info.category); break;
    case QuantityRole: result = item.slot.quantity; break;
    case ItemIdRole:   result = item.slot.itemId; break;
    case RareRole:     result = QString::fromStdString(item.info.rare); break;
    case SlotIndexRole:result = item.slot.slotIndex; break;
    case DirtyRole:    result = item.dirty; break;
    case Qt::DisplayRole:
        result = QString::fromStdString(item.info.name); break;
    default:           break;
    }

    // Log first 3 rows to diagnose
    if (index.row() < 3) {
        qDebug() << "data() row" << index.row() << "col" << index.column()
                 << "role" << role << "result" << result;
    }
    return result;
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
    qDebug() << "setItems() count:" << items_.size()
             << " first:" << (items_.isEmpty() ? "EMPTY" :
                QString::fromStdString(items_[0].info.name))
             << " roles:" << roleNames();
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
