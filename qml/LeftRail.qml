import QtQuick

// 左侧辅助栏：图层 · 外观 · 吸附 · 点阵
Card {
    id: root
    width: 54
    height: column.implicitHeight + 12
    radius: 27
    stroke: "#E4E1EF"

    property bool snapOn: false
    property bool gridOn: true

    signal layersClicked()
    signal appearanceClicked()
    signal snapToggled()
    signal gridToggled()

    Column {
        id: column
        anchors.centerIn: parent
        spacing: 4
        IconButton { icon: "layers"; onClicked: root.layersClicked() }
        IconButton { icon: "palette"; onClicked: root.appearanceClicked() }
        IconButton {
            icon: "magnet"
            selected: root.snapOn
            onClicked: root.snapToggled()
        }
        IconButton {
            icon: "grid-2x2"
            selected: !root.gridOn
            onClicked: root.gridToggled()
        }
    }
}
