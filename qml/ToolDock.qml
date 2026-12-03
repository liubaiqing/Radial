import QtQuick

// 底部工具坞：深紫胶囊，八枚等间距图标
Rectangle {
    id: root
    height: Theme.dockHeight
    width: row.implicitWidth + 22
    radius: height / 2
    color: "#302940"

    property string currentTool: "select"
    signal toolSelected(string tool)

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 24
        Repeater {
            model: [
                { tool: "select", icon: "mouse-pointer-2", tip: "选择" },
                { tool: "pen", icon: "pen-tool", tip: "折线路径" },
                { tool: "arrow", icon: "move-up-right", tip: "箭头" },
                { tool: "rect", icon: "square", tip: "矩形" },
                { tool: "text", icon: "type", tip: "文字" },
                { tool: "ellipse", icon: "circle", tip: "椭圆" },
                { tool: "curve", icon: "spline", tip: "曲线" },
                { tool: "cut", icon: "scissors", tip: "切割" }
            ]
            delegate: DockButton {
                icon: modelData.icon
                on: root.currentTool === modelData.tool
                tip: modelData.tip
                onClicked: root.toolSelected(modelData.tool)
            }
        }
    }
}
