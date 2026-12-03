import QtQuick
import QtQuick.Layouts

// 右侧三行手势提示：202 × 294（规范 §2），每行 98
Card {
    id: root
    width: 202
    height: 294
    radius: 22
    stroke: "transparent"
    elevation: 1.2

    property string activeRing: ""

    Column {
        anchors.fill: parent
        Repeater {
            model: [
                { key: "main", icon: "mouse-pointer-2", title: "操作环", hint: "长按 R" },
                { key: "library", icon: "component", title: "元件环", hint: "轻点 R 一次，再长按 R" },
                { key: "object", icon: "layers", title: "对象环", hint: "快点 R 两次，再长按 R" }
            ]
            delegate: Item {
                width: parent.width
                height: 98
                Rectangle {
                    visible: index > 0
                    width: parent.width - 28
                    height: 1
                    color: "#E5E0EF"
                    anchors.horizontalCenter: parent.horizontalCenter
                }
                ColumnLayout {
                    anchors.left: parent.left
                    anchors.leftMargin: 18
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 7
                    RowLayout {
                        spacing: 9
                        Icon {
                            Layout.alignment: Qt.AlignVCenter
                            Layout.preferredWidth: 17
                            Layout.preferredHeight: 17
                            name: modelData.icon
                            color: root.activeRing === modelData.key ? "#7040C9" : Theme.gestureIcon
                        }
                        Text {
                            Layout.alignment: Qt.AlignVCenter
                            text: modelData.title
                            font.family: Theme.sans
                            font.pixelSize: 19
                            font.weight: Font.DemiBold
                            color: root.activeRing === modelData.key ? "#7040C9" : Theme.inkToolbar
                        }
                    }
                    Text {
                        text: modelData.hint
                        font.family: Theme.sans
                        font.pixelSize: 15
                        color: "#675D7E"
                    }
                }
            }
        }
    }
}
