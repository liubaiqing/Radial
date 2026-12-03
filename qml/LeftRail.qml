import QtQuick
import QtQuick.Layouts

// 左侧辅助栏：54 × 199（规范 §2）。按钮 36，四周留 9，悬停圆不与胶囊边界相切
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
        spacing: 12
        IconButton { Layout.alignment: Qt.AlignHCenter; size: 36; iconSize: 19; icon: "layers"; onClicked: root.layersClicked() }
        IconButton { Layout.alignment: Qt.AlignHCenter; size: 36; iconSize: 19; icon: "palette"; onClicked: root.appearanceClicked() }
        IconButton { Layout.alignment: Qt.AlignHCenter; size: 36; iconSize: 19; icon: "magnet"; selected: root.snapOn; onClicked: root.snapToggled() }
        IconButton { Layout.alignment: Qt.AlignHCenter; size: 36; iconSize: 19; icon: "grid-2x2"; selected: !root.gridOn; onClicked: root.gridToggled() }
    }
}
