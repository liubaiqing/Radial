import QtQuick
import QtQuick.Layouts

// 快捷键帮助浮层
Card {
    id: root
    width: 320
    height: content.implicitHeight + 28
    radius: 18
    stroke: "#DCD8E7"
    elevation: 1.4
    signal closed()

    ColumnLayout {
        id: content
        anchors.fill: parent
        anchors.margins: 14
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            Text { text: "R 键怎么用"; font.family: Theme.sans; font.pixelSize: 15; font.weight: Font.DemiBold; color: Theme.ink; Layout.fillWidth: true }
            Text { text: "×"; font.pixelSize: 18; color: "#6A6080"; HoverHandler { cursorShape: Qt.PointingHandCursor } TapHandler { onTapped: root.closed() } }
        }
        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.divider }

        Repeater {
            model: [
                ["长按 R", "操作环：选择 / 曲线 / 矩形 / 箭头 / 文字 / 切割 / 椭圆 / 折线"],
                ["轻点 R 一次，再长按", "元件环：选学科后移向元件，松键取用"],
                ["快点 R 两次，再长按", "对象环：调层 / 对齐 / 复制 / 水平翻转"],
                ["拖出直线", "切割工具：沿延长线把所选图形分成两半"],
                ["Ctrl+K", "搜索全部 104 个元件"],
                ["Ctrl+Z / Ctrl+Shift+Z", "撤销 / 重做"],
                ["Enter", "折线落笔完成"],
                ["Esc", "取消当前手势或面板"]
            ]
            delegate: ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Text { text: modelData[0]; font.family: Theme.mono; font.pixelSize: 12; font.weight: Font.DemiBold; color: "#3D3554" }
                Text { text: modelData[1]; font.family: Theme.sans; font.pixelSize: 12; color: "#635D7E"; wrapMode: Text.WordWrap; Layout.fillWidth: true; Layout.preferredWidth: 260 }
            }
        }
    }
}
