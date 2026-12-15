import QtQuick
import QtQuick.Layouts

// 选区属性条：638 × 50（规范 §2）
Card {
    id: root
    implicitWidth: 638
    width: implicitWidth
    height: 50
    radius: 25
    stroke: Theme.attributeBorder

    property bool hasSelection: false
    property string selectionName: "三棱镜"
    property string objectSize: "270 × 270 px"
    property string rotationText: ""
    property color fillColor: Theme.artFill
    property color strokeColor: Theme.artInk
    property real strokeWidth: 1.5
    property bool locked: false
    property bool fixedRatio: false
    signal lockClicked()
    property bool multi: false
    property int selectionCount: 0

    signal copyClicked()
    signal styleClicked()
    signal groupClicked()

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 10
        spacing: 11

        Item {
            Layout.alignment: Qt.AlignVCenter
            Layout.preferredWidth: 20
            Layout.preferredHeight: 20
            Icon { anchors.centerIn: parent; width: 16; height: 16; name: "group"; color: groupHover.hovered ? Theme.groupHover : Theme.groupInk }
            HoverHandler { id: groupHover; cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: root.groupClicked() }
        }
        Text {
            Layout.alignment: Qt.AlignVCenter
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            elide: Text.ElideRight
            text: root.multi ? root.selectionCount + " 个图形" : root.selectionName
            font.family: Theme.sans
            font.pixelSize: 13
            font.weight: Font.DemiBold
            color: Theme.ink
        }
        Sep { Layout.alignment: Qt.AlignVCenter }
        Text { Layout.alignment: Qt.AlignVCenter; text: root.objectSize; font.family: Theme.mono; font.pixelSize: 12; color: Theme.inkSoft }
        Text {
            objectName: "selectionRotation"
            Layout.alignment: Qt.AlignVCenter
            visible: root.rotationText !== ""
            text: root.rotationText
            font.family: Theme.mono
            font.pixelSize: 12
            color: Theme.inkSoft
            Accessible.name: "旋转角度 " + text
        }
        Text {
            text: root.locked ? "等比" : "自由"
            color: Theme.accent
            font.pixelSize: 12
            TapHandler { enabled: !root.fixedRatio; onTapped: root.lockClicked() }
            HoverHandler { enabled: !root.fixedRatio; cursorShape: Qt.PointingHandCursor }
        }
        RowLayout {
            Layout.alignment: Qt.AlignVCenter
            spacing: 6
            TapHandler { onTapped: root.styleClicked() }
            Rectangle { Layout.alignment: Qt.AlignVCenter; Layout.preferredWidth: 15; Layout.preferredHeight: 15; radius: 8; color: root.fillColor; border.width: 1; border.color: Theme.fillBorder }
            Text { Layout.alignment: Qt.AlignVCenter; text: root.multi ? "多选" : root.fillColor.a ? "填充" : "无"; font.family: Theme.sans; font.pixelSize: 12; color: Theme.attributeInk }
        }
        RowLayout {
            Layout.alignment: Qt.AlignVCenter
            spacing: 6
            TapHandler { onTapped: root.styleClicked() }
            Rectangle { Layout.alignment: Qt.AlignVCenter; Layout.preferredWidth: 15; Layout.preferredHeight: 15; radius: 8; color: root.strokeColor }
            Text { Layout.alignment: Qt.AlignVCenter; text: root.strokeWidth.toFixed(2).replace(/\.?0+$/, "") + " px"; font.family: Theme.sans; font.pixelSize: 12; color: Theme.attributeInk }
        }
        Sep { Layout.alignment: Qt.AlignVCenter }
        IconButton { Layout.alignment: Qt.AlignVCenter; icon: "copy"; iconSize: 16; onClicked: root.copyClicked() }
        IconButton { Layout.alignment: Qt.AlignVCenter; icon: "sliders-horizontal"; iconSize: 16; onClicked: root.styleClicked() }
    }
}
