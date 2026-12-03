import QtQuick

// 圆形图标按钮：34×34，悬停浅紫底
Item {
    id: root
    property string icon: ""
    property color iconColor: Theme.ink
    property color hoverColor: "#EEE9FA"
    property bool selected: false
    property string tip: ""
    property real iconSize: 19
    property real size: 34
    signal clicked()

    implicitWidth: size
    implicitHeight: size
    opacity: enabled ? 1 : 0.4

    Rectangle {
        anchors.fill: parent
        radius: width / 2
        color: root.selected ? root.hoverColor : (hover.hovered ? root.hoverColor : "transparent")
    }
    Icon {
        anchors.centerIn: parent
        name: root.icon
        width: root.iconSize
        height: root.iconSize
        color: root.iconColor
    }
    HoverHandler { id: hover; cursorShape: root.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor }
    TapHandler { enabled: root.enabled; onTapped: root.clicked() }
}
