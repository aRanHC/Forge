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
                text: controller.scanning ? "⏳ 扫描中..." : controller.connectionStatus
                color: controller.scanning ? "#f9e2af" : (controller.connected ? "#a6e3a1" : "#6c7086")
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
                // Reset filter when category changes
                proxyModel.setFilterFixedString(searchBar.searchText)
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
                var idx = proxyModel.index(editDialog.row, 3)
                proxyModel.setData(idx, quantitySpin.value, 268697613) // ItemListModel::QuantityRole = Qt::UserRole + 3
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
            var current = processList.currentItem
            if (current && current.modelData) {
                controller.connectToProcess(current.modelData.pid)
            }
        }
    }

    // Initial connection on startup
    Component.onCompleted: {
        var ok = controller.connectToGame()
        if (!ok) {
            connectDialog.processList = controller.availableProcesses()
            connectDialog.open()
        }
    }
}
