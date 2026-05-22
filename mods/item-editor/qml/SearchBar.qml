import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

RowLayout {
    id: root

    property alias searchText: searchField.text
    property alias categoryIndex: categoryBox.currentIndex
    property var categories: []
    property bool applyEnabled: false

    signal searchChanged(string text)
    signal categoryChanged(int index)
    signal applyClicked()

    TextField {
        id: searchField
        Layout.fillWidth: true
        Layout.maximumWidth: 300
        placeholderText: "搜索物品名称..."
        onTextChanged: root.searchChanged(text)

        background: Rectangle {
            radius: 6
            color: "#1e1e2e"
            border.color: "#313244"
        }
    }

    ComboBox {
        id: categoryBox
        Layout.preferredWidth: 140
        model: ["全部分类"].concat(categories)
        onCurrentIndexChanged: root.categoryChanged(currentIndex)

        background: Rectangle {
            radius: 6
            color: "#1e1e2e"
            border.color: "#313244"
        }
    }

    Item { Layout.fillWidth: true }

    Button {
        id: applyButton
        text: "应用修改"
        enabled: root.applyEnabled
        onClicked: root.applyClicked()

        background: Rectangle {
            radius: 6
            color: applyButton.enabled ? "#a6e3a1" : "#45475a"
        }

        contentItem: Text {
            text: applyButton.text
            color: applyButton.enabled ? "#1e1e2e" : "#6c7086"
            horizontalAlignment: Text.AlignHCenter
        }
    }
}
