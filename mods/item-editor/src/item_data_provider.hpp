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
    QVector<mhr::DisplayItem> merge(const std::vector<mhr::SlotEntry>& slotEntries) const;

    // All known item IDs (for memory scanner)
    std::vector<int32_t> allIds() const;

    int itemCount() const;

private:
    QHash<int32_t, mhr::ItemInfo> items_;  // itemId → ItemInfo
    QSet<QString> categories_;
};
