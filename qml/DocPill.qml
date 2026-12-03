import QtQuick

// 文档胶囊：品牌标 · 菜单 · 文件名 · 撤销 · 重做
Card {
    id: root
    height: Theme.pillHeight
    width: row.implicitWidth + 12
    radius: height / 2
    stroke: "#DBD8E6"

    signal menuClicked()
    signal undoClicked()
    signal redoClicked()

    property bool canUndo: false
    property bool canRedo: false
    property string documentName: "未命名研究"
    property string documentTag: "插图 01"

    Row {
        id: row
        anchors.verticalCenter: parent.verticalCenter
        anchors.left: parent.left
        anchors.leftMargin: 7
        spacing: 9

        Rectangle {
            width: 36
            height: 36
            radius: 18
            color: Theme.accent
            Icon {
                anchors.centerIn: parent
                width: 20
                height: 20
                name: "spline"
                color: "#FFFFFF"
                weight: 2
            }
        }

        IconButton {
            icon: "menu"
            iconSize: 19
            onClicked: root.menuClicked()
        }

        Rectangle { width: 1; height: 20; color: Theme.divider }

        Row {
            spacing: 6
            anchors.verticalCenter: parent.verticalCenter
            Text {
                text: root.documentName
                font.family: Theme.sans
                font.pixelSize: 13
                font.weight: Font.DemiBold
                color: "#3D3554"
                anchors.verticalCenter: parent.verticalCenter
            }
            Text {
                text: "/"
                font.family: Theme.sans
                font.pixelSize: 13
                color: "#A99EBD"
                anchors.verticalCenter: parent.verticalCenter
            }
            Text {
                text: root.documentTag
                font.family: Theme.sans
                font.pixelSize: 13
                color: "#645E75"
                anchors.verticalCenter: parent.verticalCenter
            }
            Icon {
                width: 14
                height: 14
                name: "chevron-down"
                color: "#8E86A3"
                weight: 2
                anchors.verticalCenter: parent.verticalCenter
            }
        }

        Rectangle { width: 1; height: 20; color: Theme.divider }

        IconButton {
            icon: "undo-2"
            enabled: root.canUndo
            onClicked: root.undoClicked()
        }
        IconButton {
            icon: "redo-2"
            enabled: root.canRedo
            onClicked: root.redoClicked()
        }
    }
}
