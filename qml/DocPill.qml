import QtQuick
import QtQuick.Layouts

// 文档胶囊：478 × 54（规范 §2）
Card {
    id: root
    width: 478
    height: 54
    radius: height / 2
    stroke: "#DBD8E6"

    signal menuClicked()
    signal undoClicked()
    signal redoClicked()

    property bool canUndo: false
    property bool canRedo: false
    property string documentName: "未命名研究"
    property string documentTag: "插图 01"

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 7
        anchors.rightMargin: 9
        spacing: 11

        Rectangle {
            Layout.alignment: Qt.AlignVCenter
            Layout.preferredWidth: 36
            Layout.preferredHeight: 36
            radius: 18
            color: Theme.accent
            Icon { anchors.centerIn: parent; width: 20; height: 20; name: "spline"; color: "#FFFFFF"; weight: 2 }
        }

        IconButton { Layout.alignment: Qt.AlignVCenter; icon: "menu"; iconSize: 19; onClicked: root.menuClicked() }

        Sep { Layout.alignment: Qt.AlignVCenter }

        RowLayout {
            Layout.alignment: Qt.AlignVCenter
            Layout.fillWidth: true
            spacing: 8
            Text {
                Layout.alignment: Qt.AlignVCenter
                text: root.documentName
                font.family: Theme.sans
                font.pixelSize: 13
                font.weight: Font.DemiBold
                color: "#3D3554"
            }
            Text { Layout.alignment: Qt.AlignVCenter; text: "/"; font.family: Theme.sans; font.pixelSize: 13; color: "#A99EBD" }
            Text { Layout.alignment: Qt.AlignVCenter; text: root.documentTag; font.family: Theme.sans; font.pixelSize: 13; color: "#645E75" }
            Icon { Layout.alignment: Qt.AlignVCenter; Layout.preferredWidth: 14; Layout.preferredHeight: 14; name: "chevron-down"; color: "#8E86A3"; weight: 2 }
            Item { Layout.fillWidth: true; Layout.preferredHeight: 1 }
        }

        Sep { Layout.alignment: Qt.AlignVCenter }

        IconButton { Layout.alignment: Qt.AlignVCenter; icon: "undo-2"; enabled: root.canUndo; onClicked: root.undoClicked() }
        IconButton { Layout.alignment: Qt.AlignVCenter; icon: "redo-2"; enabled: root.canRedo; onClicked: root.redoClicked() }
    }
}
