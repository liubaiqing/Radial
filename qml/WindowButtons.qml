import QtQuick

// 右上角自绘窗口按钮
Row {
    id: root
    spacing: 8
    signal minimizeClicked()
    signal maximizeClicked()
    signal closeClicked()

    Repeater {
        model: [
            { icon: "minimize", tip: "最小化" },
            { icon: "maximize", tip: "最大化" },
            { icon: "x", tip: "关闭" }
        ]
        delegate: Item {
            width: 30
            height: 30
            Rectangle {
                anchors.fill: parent
                radius: width / 2
                color: bg.hovered ? (modelData.icon === "x" ? Theme.dangerWash : Theme.thinBorder) : "transparent"
            }
            Icon {
                anchors.centerIn: parent
                width: 15
                height: 15
                name: modelData.icon
                color: modelData.icon === "x" && bg.hovered ? Theme.dangerStrong
                     : bg.hovered ? Theme.ink : Theme.windowControlInk
                weight: 1.8
            }
            HoverHandler { id: bg; cursorShape: Qt.PointingHandCursor }
            TapHandler {
                onTapped: {
                    if (modelData.icon === "minimize") root.minimizeClicked();
                    else if (modelData.icon === "maximize") root.maximizeClicked();
                    else root.closeClicked();
                }
            }
        }
    }
}
