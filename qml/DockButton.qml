import QtQuick
import QtQuick.Controls

// 底部工具坞按钮：40×40，选中为深紫圆底白图标
Item {
    id: root
    property string icon: ""
    property bool on: false
    property string tip: ""
    ToolTip.visible: hover.hovered && tip.length > 0
    ToolTip.delay: 450
    ToolTip.text: tip
    signal clicked()

    implicitWidth: 40
    implicitHeight: 40
    opacity: enabled ? 1 : 0.35

    Rectangle {
        anchors.fill: parent
        radius: width / 2
        color: root.on ? Theme.toolSelected : (hover.hovered ? Theme.dockHover : "transparent")
    }
    Icon {
        anchors.centerIn: parent
        width: 24
        height: 24
        name: root.icon
        color: Theme.dockInk
        weight: 1.7
    }
    HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
    TapHandler { enabled: root.enabled; onTapped: root.clicked() }
}
