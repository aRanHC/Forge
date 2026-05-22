import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

TableView {
    id: root

    clip: true
    columnSpacing: 0
    rowSpacing: 0
    columnWidthProvider: function(col) { return root.columnWidth(col) }
    rowHeightProvider: function(row) { return 36 }

    delegate: Rectangle {
        implicitWidth: root.columnWidth(column)
        implicitHeight: 36
        color: row % 2 === 0 ? "transparent" : Qt.rgba(1, 1, 1, 0.03)

        border.color: (column === 3 && model && model.isDirty) ? "#f9e2af" : "transparent"
        border.width: (model && model.isDirty) ? 1 : 0

        // Column 0: Row index
        Label {
            anchors.fill: parent
            anchors.margins: 4
            visible: column === 0
            text: String(row + 1)
            color: "#6c7086"
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            font.pixelSize: 12
        }

        // Column 1: Item name
        Label {
            anchors.fill: parent
            anchors.margins: 4
            visible: column === 1
            text: model ? (model.itemName || "") : ""
            color: "#cdd6f4"
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
            font.pixelSize: 13
        }

        // Column 2: Category
        Rectangle {
            anchors.fill: parent
            anchors.margins: 2
            visible: column === 2
            radius: 4
            color: {
                var cat = model ? (model.category || "") : ""
                if (cat === "Consume") return Qt.rgba(0.54, 0.71, 0.98, 0.2)
                if (cat.indexOf("Material") >= 0) return Qt.rgba(0.95, 0.55, 0.73, 0.2)
                if (cat.indexOf("Ammo") >= 0) return Qt.rgba(0.65, 0.89, 0.63, 0.2)
                return Qt.rgba(0.75, 0.75, 0.75, 0.15)
            }
            Label {
                anchors.centerIn: parent
                text: model ? (model.category || "") : ""
                color: "#cdd6f4"
                font.pixelSize: 11
            }
        }

        // Column 3: Quantity
        Label {
            anchors.fill: parent
            anchors.margins: 4
            visible: column === 3
            text: model ? String(model.quantity || 0) : "0"
            color: (model && model.isDirty) ? "#f9e2af" : "#a6e3a1"
            horizontalAlignment: Text.AlignRight
            verticalAlignment: Text.AlignVCenter
            font.pixelSize: 13
            font.bold: model && model.isDirty
            rightPadding: 8
        }

        // Column 4: Item ID
        Label {
            anchors.fill: parent
            anchors.margins: 4
            visible: column === 4
            text: model ? String(model.itemId || 0).padStart(4, '0') : "0000"
            color: "#6c7086"
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            font.pixelSize: 11
        }

        // Column 5: Rarity
        Label {
            anchors.fill: parent
            anchors.margins: 4
            visible: column === 5
            text: model ? (model.rare || "") : ""
            color: {
                var r = model ? (model.rare || "") : ""
                if (r.indexOf("Ra7") >= 0 || r.indexOf("Ra8") >= 0
                    || r.indexOf("Ra9") >= 0 || r.indexOf("Ra10") >= 0)
                    return "#fab387"
                return "#f9e2af"
            }
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            font.pixelSize: 12
            font.bold: true
        }
    }

    function columnWidth(col) {
        switch (col) {
        case 0: return 40
        case 1: return 200
        case 2: return 100
        case 3: return 80
        case 4: return 70
        case 5: return 60
        default: return 80
        }
    }
}
