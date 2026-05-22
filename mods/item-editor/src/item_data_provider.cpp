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
    const std::vector<mhr::SlotEntry>& slotEntries) const
{
    QVector<mhr::DisplayItem> result;
    result.reserve(static_cast<int>(slotEntries.size()));

    for (const auto& slot : slotEntries) {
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

std::vector<int32_t> ItemDataProvider::allIds() const {
    std::vector<int32_t> ids;
    ids.reserve(items_.size());
    for (auto it = items_.begin(); it != items_.end(); ++it)
        ids.push_back(it.key());
    return ids;
}
