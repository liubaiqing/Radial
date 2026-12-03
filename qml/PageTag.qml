import QtQuick
import QtQuick.Layouts

// 左下画板导航：213 × 48（规范 §2）
Card {
    id: root
    width: 213
    height: 48
    radius: 24
    stroke: "#E4E1EF"

    property string label: "画板 1 / 1"
    property string toolName: "选择"
    signal addClicked()

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 10
        spacing: 10

        Icon { Layout.alignment: Qt.AlignVCenter; Layout.preferredWidth: 16; Layout.preferredHeight: 16; name: "panels-top-left"; color: "#6A6080" }
        Text { Layout.alignment: Qt.AlignVCenter; text: root.label; font.family: Theme.sans; font.pixelSize: 13; color: "#4A4258" }
        Item { Layout.fillWidth: true; Layout.preferredHeight: 1 }
        Sep { Layout.alignment: Qt.AlignVCenter }
        IconButton { Layout.alignment: Qt.AlignVCenter; icon: "plus"; iconSize: 17; onClicked: root.addClicked() }
    }
}
