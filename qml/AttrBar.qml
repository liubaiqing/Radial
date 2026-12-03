import QtQuick

// 选区属性条：编组 · 名称 · 尺寸 · 填充 · 描边 · 复制 · 属性设置
Card {
    id: root
    height: 50
    width: row.implicitWidth + 26
    radius: 25
    stroke: "#E0DCEA"

    property bool hasSelection: false
    property string objectName: "三棱镜"
    property string objectSize: "270 × 270 px"
    property color fillColor: Theme.artFill
    property real strokeWidth: 1.5
    property bool multi: false
    property int selectionCount: 0

    signal copyClicked()
    signal styleClicked()

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 11
        Icon { width: 16; height: 16; name: "group"; color: "#6A6080"; anchors.verticalCenter: parent.verticalCenter }
        Text {
            text: root.multi ? root.selectionCount + " 个图形" : root.objectName
            font.family: Theme.sans
            font.pixelSize: 13
            font.weight: Font.DemiBold
            color: Theme.ink
            anchors.verticalCenter: parent.verticalCenter
        }
        Rectangle { width: 1; height: 18; color: Theme.divider }
        Text {
            text: root.objectSize
            font.family: Theme.mono
            font.pixelSize: 12
            color: "#635D7E"
            anchors.verticalCenter: parent.verticalCenter
        }
        Rectangle { width: 1; height: 18; color: Theme.divider }
        Row {
            spacing: 6
            anchors.verticalCenter: parent.verticalCenter
            Rectangle { width: 15; height: 15; radius: 8; color: root.fillColor; border.width: 1; border.color: "#C4BED2"; anchors.verticalCenter: parent.verticalCenter }
            Text { text: "混合"; font.family: Theme.sans; font.pixelSize: 12; color: "#493B61"; anchors.verticalCenter: parent.verticalCenter }
        }
        Row {
            spacing: 6
            anchors.verticalCenter: parent.verticalCenter
            Rectangle { width: 15; height: 15; radius: 8; color: Theme.artInk; anchors.verticalCenter: parent.verticalCenter }
            Text { text: root.strokeWidth + " px"; font.family: Theme.sans; font.pixelSize: 12; color: "#493B61"; anchors.verticalCenter: parent.verticalCenter }
        }
        Rectangle { width: 1; height: 18; color: Theme.divider }
        IconButton { icon: "copy"; iconSize: 16; onClicked: root.copyClicked() }
        IconButton { icon: "sliders-horizontal"; iconSize: 16; onClicked: root.styleClicked() }
    }
}
