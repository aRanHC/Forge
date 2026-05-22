import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

TableView {
    id: root

    property var model: null

    anchors.fill: parent
    clip: true
    columnSpacing: 0
    rowSpacing: 0

    model: root.model

    delegate: Rectangle {
        id: cell
        implicitWidth: columnWidth(column)
        implicitHeight: 36
        color: row % 2 === 0 ? "transparent" : Qt.rgba(1, 1, 1, 0.03)

        // Dirty highlight border
        border.color: {
            if (column === 3 && model && model.isDirty) return "#f9e2af"
            return "transparent"
        }
        border.width: model && model.isDirty ? 1 : 0

        // Content based on column
        Loader {
            anchors.fill: parent
            anchors.margins: 4

            sourceComponent: {
                switch (column) {
                case 0: return indexComponent
                case 1: return nameComponent
                case 2: return categoryComponent
                case 3: return quantityComponent
                case 4: return itemIdComponent
                case 5: return rareComponent
                default: return emptyComponent
                }
            }
        }

        // Column-specific components
        Component { id: emptyComponent; Item {} }

        Component {
            id: indexComponent
            Label {
                text: row + 1
                color: "#6c7086"
                verticalAlignment: Text.AlignVCenter
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: 12
            }
        }

        Component {
            id: nameComponent
            Label {
                text: model ? model.itemName || "" : ""
                color: "#cdd6f4"
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
                font.pixelSize: 13
            }
        }

        Component {
            id: categoryComponent
            Rectangle {
                radius: 4
                color: {
                    var cat = model ? model.category || "" : ""
                    if (cat === "Consume") return Qt.rgba(0.54, 0.71, 0.98, 0.2)
                    if (cat.indexOf("Material") >= 0) return Qt.rgba(0.95, 0.55, 0.73, 0.2)
                    if (cat.indexOf("Ammo") >= 0) return Qt.rgba(0.65, 0.89, 0.63, 0.2)
                    return Qt.rgba(0.75, 0.75, 0.75, 0.15)
                }
                Label {
                    anchors.centerIn: parent
                    text: model ? model.category || "" : ""
                    color: "#cdd6f4"
                    font.pixelSize: 11
                }
            }
        }

        Component {
            id: quantityComponent
            Label {
                text: model ? model.quantity || 0 : 0
                color: model && model.isDirty ? "#f9e2af" : "#a6e3a1"
                verticalAlignment: Text.AlignVCenter
                horizontalAlignment: Text.AlignRight
                font.pixelSize: 13
                font.bold: model && model.isDirty
                rightPadding: 8
            }
        }

        Component {
            id: itemIdComponent
            Label {
                text: model ? String(model.itemId || 0).padStart(4, '0') : "0000"
                color: "#6c7086"
                verticalAlignment: Text.AlignVCenter
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: 11
            }
        }

        Component {
            id: rareComponent
            Label {
                text: model ? model.rare || "" : ""
                color: {
                    var r = model ? model.rare || "" : ""
                    if (r.indexOf("Ra7") >= 0 || r.indexOf("Ra8") >= 0 || r.indexOf("Ra9") >= 0 || r.indexOf("Ra10") >= 0)
                        return "#fab387"
                    return "#f9e2af"
                }
                verticalAlignment: Text.AlignVCenter
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: 12
                font.bold: true
            }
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
