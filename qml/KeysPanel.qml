import QtQuick
import QtQuick.Controls as Controls

Rectangle {
    id: root
    width: 650
    height: 70
    radius: 35
    color: Theme.inkToolbar
    property string activeRing: ""
    signal ringClicked(string name)
    Row {
        anchors.fill: parent
        anchors.margins: 8
        Repeater {
            model: [
                {key:"main",title:"操作环",hint:"长按 R"},
                {key:"library",title:"元件环",hint:"轻点 R 一次，再长按"},
                {key:"object",title:"对象环",hint:"轻点 R 两次，再长按"}
            ]
            Controls.Button {
                id: chip
                required property var modelData
                objectName: "ringStatus-" + modelData.key
                width: (root.width-16)/3
                height: root.height-16
                text: modelData.title
                Accessible.description: modelData.hint + "，点击固定或收起"
                onClicked: root.ringClicked(modelData.key)
                background: Rectangle {
                    radius: height/2
                    color: root.activeRing === chip.modelData.key || chip.hovered ? Theme.toolSelected : "transparent"
                    border.color: chip.visualFocus ? Theme.ringCenterSub : "transparent"
                }
                contentItem: Item {
                    Text { x: 10; y: 0; text: chip.text; font.family: Theme.sans; font.weight: Font.DemiBold; font.pixelSize: 14; color: Theme.surface }
                    Text { x: 10; y: 23; text: chip.modelData.hint; font.family: Theme.sans; font.pixelSize: 11; color: Theme.ringCenterSub }
                }
                HoverHandler { cursorShape: Qt.PointingHandCursor }
            }
        }
    }
}
