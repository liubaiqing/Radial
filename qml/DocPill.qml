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
    signal deleteClicked()

    property bool menuOpen: false
    property bool canUndo: false
    property bool canRedo: false
    property string documentName: "未命名工程"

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

        IconButton { Layout.alignment: Qt.AlignVCenter; icon: "menu"; iconSize: 19; selected: root.menuOpen; onClicked: root.menuClicked() }

        Sep { Layout.alignment: Qt.AlignVCenter }

        Text {
            Layout.alignment: Qt.AlignVCenter
            Layout.fillWidth: true
            Layout.leftMargin: 7
            text: root.documentName
            elide: Text.ElideMiddle
            font.family: Theme.sans
            font.pixelSize: 13
            font.weight: Font.DemiBold
            color: Theme.ink
        }
        IconButton {
            objectName: "deleteProjectButton"
            Layout.alignment: Qt.AlignVCenter
            icon: "trash"
            iconSize: 17
            iconColor: Theme.danger
            hoverColor: Theme.dangerTint
            tip: "删除工程"
            Accessible.role: Accessible.Button
            Accessible.name: tip
            Accessible.onPressAction: root.deleteClicked()
            onClicked: root.deleteClicked()
        }

        Sep { Layout.alignment: Qt.AlignVCenter }

        IconButton { Layout.alignment: Qt.AlignVCenter; icon: "undo-2"; enabled: root.canUndo; onClicked: root.undoClicked() }
        IconButton { Layout.alignment: Qt.AlignVCenter; icon: "redo-2"; enabled: root.canRedo; onClicked: root.redoClicked() }
    }
}
