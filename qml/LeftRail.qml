import QtQuick
import QtQuick.Layouts

// 左侧辅助栏：54 × 199（规范 §2），四枚 40 图标
Card {
    id: root
    width: 54
    height: 199
    radius: 27
    stroke: "#E4E1EF"

    property bool snapOn: false
    property bool gridOn: true

    signal layersClicked()
    signal appearanceClicked()
    signal snapToggled()
    signal gridToggled()

    ColumnLayout {
        anchors.centerIn: parent
        spacing: 13
        IconButton { Layout.alignment: Qt.AlignHCenter; size: 40; iconSize: 20; icon: "layers"; onClicked: root.layersClicked() }
        IconButton { Layout.alignment: Qt.AlignHCenter; size: 40; iconSize: 20; icon: "palette"; onClicked: root.appearanceClicked() }
        IconButton { Layout.alignment: Qt.AlignHCenter; size: 40; iconSize: 20; icon: "magnet"; selected: root.snapOn; onClicked: root.snapToggled() }
        IconButton { Layout.alignment: Qt.AlignHCenter; size: 40; iconSize: 20; icon: "grid-2x2"; selected: !root.gridOn; onClicked: root.gridToggled() }
    }
}
