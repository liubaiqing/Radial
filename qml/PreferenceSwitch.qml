import QtQuick
import QtQuick.Controls as C
C.Switch {
    id: control
    implicitHeight: 40
    padding: 0
    indicator: Rectangle {
        width: 40; height: 24; x: control.width-width; anchors.verticalCenter: parent.verticalCenter
        radius: height/2; color: control.checked ? Theme.accent : Theme.divider
        border.width: control.visualFocus || control.hovered ? 2 : 0; border.color: Theme.inkSoft
        Rectangle { x: control.checked ? 19 : 3; y: 3; width: 18; height: 18; radius: 9; color: Theme.surface }
    }
    contentItem: Text {
        rightPadding: 50; text: control.text; verticalAlignment: Text.AlignVCenter
        color: Theme.ink; font.family: Theme.sans; font.pixelSize: Theme.labelSize
    }
}
