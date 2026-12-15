import QtQuick
import QtQuick.Controls as C
import QtQuick.Layouts

C.Dialog {
    id: dialog
    anchors.centerIn: parent
    modal: true
    focus: true
    width: Math.min(432, parent.width - 48)
    padding: Theme.dialogPadding
    spacing: 0
    property string confirmText: "完成"
    property string cancelText: "取消"
    property bool cancellable: false
    property bool destructive: false
    property string alternateText: ""
    signal alternateRequested()
    closePolicy: C.Popup.CloseOnEscape | C.Popup.CloseOnPressOutside
    C.Overlay.modal: Rectangle { color: Theme.dialogShade }
    background: Rectangle {
        radius: Theme.dialogRadius
        color: Theme.surface
        border.color: Theme.divider
    }
    header: Item {
        implicitHeight: 68
        Text { anchors.left: parent.left; anchors.leftMargin: Theme.dialogPadding; anchors.verticalCenter: parent.verticalCenter
            text: dialog.title; color: Theme.ink; font.family: Theme.sans; font.pixelSize: Theme.headingSize; font.weight: Font.DemiBold }
        Rectangle { anchors.bottom: parent.bottom; width: parent.width-48; anchors.horizontalCenter: parent.horizontalCenter; height: 1; color: Theme.divider }
    }
    footer: Item {
        implicitHeight: 64
        Row {
            anchors.right: parent.right; anchors.rightMargin: Theme.dialogPadding; anchors.top: parent.top
            spacing: 8
            Repeater {
                model: {
                    const buttons = dialog.cancellable ? [dialog.cancelText] : [];
                    if (dialog.alternateText) buttons.push(dialog.alternateText);
                    buttons.push(dialog.confirmText);
                    return buttons;
                }
                C.Button {
                    required property string modelData
                    property bool primary: modelData === dialog.confirmText
                    objectName: primary ? "dialogConfirm" : modelData === dialog.alternateText ? "dialogAlternate" : "dialogCancel"
                    text: modelData; implicitWidth: Math.max(78, implicitContentWidth + 24); implicitHeight: 36
                    onClicked: {
                        if (primary) dialog.accept()
                        else if (modelData === dialog.alternateText) dialog.alternateRequested()
                        else dialog.reject()
                    }
                    background: Rectangle {
                        radius: height/2
                        color: !parent.primary ? Theme.sector
                             : dialog.destructive ? (parent.hovered ? Theme.dangerHover : Theme.danger)
                             : (parent.hovered ? Theme.toolSelected : Theme.inkToolbar)
                        border.width: parent.visualFocus ? 2 : 0; border.color: Theme.accent
                    }
                    contentItem: Text { text: parent.text; color: parent.primary ? Theme.surface : Theme.ink
                        horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; font.family: Theme.sans; font.pixelSize: Theme.labelSize }
                }
            }
        }
    }
}
