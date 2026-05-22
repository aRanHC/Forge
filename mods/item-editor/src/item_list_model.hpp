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
