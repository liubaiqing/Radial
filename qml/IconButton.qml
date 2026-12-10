import QtQuick
import QtQuick.Controls

// 圆形图标按钮：34×34，悬停浅紫底
Item {
    id: root
    property string icon: ""
    property color iconColor: Theme.ink
    property color hoverColor: "#EEE9FA"
    property bool selected: false
    property string tip: ({"layers":"图层","palette":"对象属性","magnet":"吸附","grid-2x2":"点阵","menu":"工程与设置","undo-2":"撤销","redo-2":"重做","fullscreen":"适配画板","sliders-horizontal":"对象属性","copy":"创建副本"})[icon] || ""
    ToolTip.visible: hover.hovered && tip !== ""
    ToolTip.text: tip
    ToolTip.delay: 450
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
