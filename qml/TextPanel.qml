import QtQuick
import QtQuick.Layouts

// 插入图注 / 公式的浮层
Card {
    id: root
    width: 340
    height: 150
    radius: 18
    stroke: Theme.menuBorder
    elevation: 1.4

    property point at: Qt.point(0, 0)
    property bool formula: false
    signal submitted(string text)
    signal cancelled()

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 10

        Text {
            text: root.formula ? "插入公式（LaTeX）" : "插入图注"
            font.family: Theme.sans
            font.pixelSize: 15
            font.weight: Font.DemiBold
            color: Theme.ink
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 38
            radius: 8
            color: Theme.surface
            border.width: 1
            border.color: input.activeFocus ? Theme.inputFocus : Theme.inputOutline
            TextInput {
                id: input
                anchors.fill: parent
                anchors.margins: 8
                verticalAlignment: TextInput.AlignVCenter
                font.family: root.formula ? Theme.mono : Theme.sans
                font.pixelSize: 14
                color: Theme.ink
                clip: true
                focus: false
                onAccepted: root.submitted(text)
                Keys.onEscapePressed: root.cancelled()
            }
        }
        RowLayout {
            Layout.alignment: Qt.AlignRight
            spacing: 8
            Rectangle {
                implicitWidth: 64; implicitHeight: 32; radius: 16
                color: hoverCancel.hovered ? Theme.cancelHover : "transparent"
                border.width: 1; border.color: Theme.divider
                Text { anchors.centerIn: parent; text: "取消"; font.family: Theme.sans; font.pixelSize: 13; color: Theme.labelSoft }
                HoverHandler { id: hoverCancel; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: root.cancelled() }
            }
            Rectangle {
                implicitWidth: 76; implicitHeight: 32; radius: 16
                color: hoverOk.hovered ? Theme.pressedInk : Theme.ink
                Text { anchors.centerIn: parent; text: "放到画板"; font.family: Theme.sans; font.pixelSize: 13; font.weight: Font.DemiBold; color: Theme.onAccent }
                HoverHandler { id: hoverOk; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: root.submitted(input.text) }
            }
        }
    }
    onVisibleChanged: if (visible) { input.text = ""; input.forceActiveFocus() }
}
