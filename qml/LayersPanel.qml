import QtQuick
import QtQuick.Layouts

// 图层面板：列出全部对象，可选中、调层、删除
Card {
    id: root
    width: 268
    height: Math.min(420, 64 + list.contentHeight)
    radius: 18
    stroke: "#DCD8E7"
    elevation: 1.3

    property QtObject backend
    property var rows: []
    signal closed()

    function refresh() { rows = backend ? backend.layerList() : [] }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 14
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            Text { text: "图层"; font.family: Theme.sans; font.pixelSize: 15; font.weight: Font.DemiBold; color: Theme.ink; Layout.fillWidth: true }
            Text { text: "×"; font.pixelSize: 18; color: "#6A6080"; TapHandler { onTapped: root.closed() } HoverHandler { cursorShape: Qt.PointingHandCursor } }
        }

        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.divider }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(300, contentHeight)
            clip: true
            model: root.rows
            delegate: Rectangle {
                width: list.width
                height: 32
                radius: 6
                color: modelData.selected ? "#EFEAFA" : (rowHover.hovered ? "#F5F2FA" : "transparent")
                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    text: modelData.label + "　·　" + modelData.id
                    font.family: Theme.sans
                    font.pixelSize: 12
                    color: modelData.selected ? "#463360" : "#4A4258"
                }
                HoverHandler { id: rowHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: { backend.command({ op: "select", ids: [modelData.id] }); root.refresh() } }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            Repeater {
                model: [["置顶", "front"], ["上移", "up"], ["下移", "down"], ["置底", "back"]]
                delegate: Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 28
                    radius: 14
                    color: btnHover.hovered ? "#EFECF5" : "transparent"
                    border.width: 1
                    border.color: "#DDDAEC"
                    Text { anchors.centerIn: parent; text: modelData[0]; font.family: Theme.sans; font.pixelSize: 12; color: "#514A64" }
                    HoverHandler { id: btnHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: { backend.command({ op: "layer", mode: modelData[1] }); root.refresh() } }
                }
            }
        }
    }
}
