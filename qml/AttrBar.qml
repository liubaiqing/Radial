import QtQuick
import QtQuick.Layouts

// 选区属性条：638 × 50（规范 §2）
Card {
    id: root
    width: 638
    height: 50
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
            Icon { anchors.centerIn: parent; width: 16; height: 16; name: "group"; color: groupHover.hovered ? "#6949BC" : "#6A6080" }
            HoverHandler { id: groupHover; cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: root.groupClicked() }
        }
        Text {
            Layout.alignment: Qt.AlignVCenter
            text: root.multi ? root.selectionCount + " 个图形" : root.objectName
            font.family: Theme.sans
            font.pixelSize: 13
            font.weight: Font.DemiBold
            color: Theme.ink
        }
        Sep { Layout.alignment: Qt.AlignVCenter }
        Text { Layout.alignment: Qt.AlignVCenter; text: root.objectSize; font.family: Theme.mono; font.pixelSize: 12; color: "#635D7E" }
        Item { Layout.fillWidth: true; Layout.preferredHeight: 1 }
        RowLayout {
            Layout.alignment: Qt.AlignVCenter
            spacing: 6
            Rectangle { Layout.alignment: Qt.AlignVCenter; Layout.preferredWidth: 15; Layout.preferredHeight: 15; radius: 8; color: root.fillColor; border.width: 1; border.color: "#C4BED2" }
            Text { Layout.alignment: Qt.AlignVCenter; text: "混合"; font.family: Theme.sans; font.pixelSize: 12; color: "#493B61" }
        }
        RowLayout {
            Layout.alignment: Qt.AlignVCenter
            spacing: 6
            Rectangle { Layout.alignment: Qt.AlignVCenter; Layout.preferredWidth: 15; Layout.preferredHeight: 15; radius: 8; color: Theme.artInk }
            Text { Layout.alignment: Qt.AlignVCenter; text: root.strokeWidth + " px"; font.family: Theme.sans; font.pixelSize: 12; color: "#493B61" }
        }
        Sep { Layout.alignment: Qt.AlignVCenter }
        IconButton { Layout.alignment: Qt.AlignVCenter; icon: "copy"; iconSize: 16; onClicked: root.copyClicked() }
        IconButton { Layout.alignment: Qt.AlignVCenter; icon: "sliders-horizontal"; iconSize: 16; onClicked: root.styleClicked() }
    }
}
