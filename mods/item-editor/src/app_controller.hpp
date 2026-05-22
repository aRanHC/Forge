#pragma once

#include "item_data_provider.hpp"
#include "item_list_model.hpp"
#include "mhr/engine.hpp"

#include <QObject>
#include <QSortFilterProxyModel>
#include <QString>
#include <QVariantList>

class AppController : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool connected READ isConnected NOTIFY connectedChanged)
    Q_PROPERTY(int dirtyCount READ dirtyCount NOTIFY dirtyCountChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY totalCountChanged)
    Q_PROPERTY(QString connectionStatus READ connectionStatus NOTIFY connectionStatusChanged)
    Q_PROPERTY(QStringList categories READ categories CONSTANT)
    Q_PROPERTY(bool scanning READ isScanning NOTIFY scanningChanged)

public:
    explicit AppController(QObject* parent = nullptr);

    bool isConnected() const;
    bool isScanning() const;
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
    void scanningChanged();
    void applyResult(bool success, const QString& message);

private:
    void updateConnectionStatus();
    void performScan();

    mhr::Engine engine_;
    ItemDataProvider dataProvider_;
    ItemListModel itemModel_;
    QSortFilterProxyModel proxyModel_;

    bool connected_ = false;
    bool scanning_ = false;
    std::vector<int32_t> cachedIds_;
};
