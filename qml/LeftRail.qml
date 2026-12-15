import QtQuick
import QtQuick.Layouts

// 左侧辅助栏：54 × 199（规范 §2）。按钮 36，四周留 9，悬停圆不与胶囊边界相切。
// 图层与外观为「面板开关」：按下后锁定浅紫激活态；吸附与点阵是独立开关。
Card {
    id: root
    width: 54
    height: 199
    radius: 27
    stroke: Theme.railBorder

    property bool snapOn: false
    property bool gridOn: true
    property bool layersOn: false
    property bool appearanceOn: false

    signal layersToggled()
    signal appearanceToggled()
    signal snapToggled()
    signal gridToggled()

    ColumnLayout {
        anchors.centerIn: parent
        spacing: 12
        IconButton {
            Layout.alignment: Qt.AlignHCenter
            size: 36; iconSize: 19; icon: "layers"
            selected: root.layersOn
            onClicked: root.layersToggled()
        }
        IconButton {
            Layout.alignment: Qt.AlignHCenter
            size: 36; iconSize: 19; icon: "palette"
            selected: root.appearanceOn
            onClicked: root.appearanceToggled()
        }
        IconButton {
            Layout.alignment: Qt.AlignHCenter
            size: 36; iconSize: 19; icon: "magnet"
            selected: root.snapOn
            onClicked: root.snapToggled()
        }
        IconButton {
            Layout.alignment: Qt.AlignHCenter
            size: 36; iconSize: 19; icon: "grid-2x2"
            selected: !root.gridOn
            onClicked: root.gridToggled()
        }
    }
}
