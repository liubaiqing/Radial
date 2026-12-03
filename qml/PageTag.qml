import QtQuick

// 左下画板导航
Card {
    id: root
    height: 48
    width: row.implicitWidth + 24
    radius: 24
    stroke: "#E4E1EF"

    property string label: "画板 1 / 1"
    property string toolName: "选择"
    signal addClicked()

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 10
        Icon { width: 16; height: 16; name: "panels-top-left"; color: "#6A6080"; anchors.verticalCenter: parent.verticalCenter }
        Text {
            text: root.label
            font.family: Theme.sans
            font.pixelSize: 13
            color: "#4A4258"
            anchors.verticalCenter: parent.verticalCenter
        }
        Rectangle { width: 1; height: 18; color: Theme.divider }
        IconButton { icon: "plus"; iconSize: 17; onClicked: root.addClicked() }
    }
}
