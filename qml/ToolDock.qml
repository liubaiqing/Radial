import QtQuick
import QtQuick.Layouts

// 底部工具坞：520 × 72（规范 §2），八枚 40 图标，中心间距 64
Rectangle {
    id: root
    width: 520
    height: 72
    radius: height / 2
    color: Theme.toolbarText

    property string currentTool: "select"
    signal toolSelected(string tool)

    RowLayout {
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
                Layout.alignment: Qt.AlignVCenter
                icon: modelData.icon
                on: root.currentTool === modelData.tool
                tip: modelData.tip
                onClicked: root.toolSelected(modelData.tool)
            }
        }
    }
}
