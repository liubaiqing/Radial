import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls

// 文档胶囊：478 × 54（规范 §2）
Card {
    id: root
    width: 478
    height: 54
    radius: height / 2
    stroke: Theme.headerBorder

    signal renameRequested(string name)
    signal menuClicked()
    signal undoClicked()
    signal redoClicked()
    signal deleteClicked()

    property bool menuOpen: false
    property bool canUndo: false
    property bool canRedo: false
    property string documentName: "未命名工程"

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 7
        anchors.rightMargin: 9
        spacing: 11

        Rectangle {
            Layout.alignment: Qt.AlignVCenter
            Layout.preferredWidth: 36
            Layout.preferredHeight: 36
            radius: 18
            color: Theme.accent
            Icon { anchors.centerIn: parent; width: 20; height: 20; objectName: "brandMark"; name: brand.logo; color: Theme.contrastInk; weight: 2 }
        }

        IconButton { Layout.alignment: Qt.AlignVCenter; icon: "menu"; iconSize: 19; selected: root.menuOpen; onClicked: root.menuClicked() }

        Sep { Layout.alignment: Qt.AlignVCenter }

        Item {
            objectName: "projectTitle"
            Layout.alignment: Qt.AlignVCenter
            Layout.fillWidth: true
            Layout.preferredHeight: 34
            Text {
                id: titleLabel
                anchors.fill: parent
                anchors.margins: 7
                verticalAlignment: Text.AlignVCenter
                visible: !nameField.visible
                text: root.documentName
                elide: Text.ElideMiddle
                font.family: Theme.sans
                font.pixelSize: 13
                font.weight: Font.DemiBold
                color: Theme.ink
            }
            MouseArea {
                anchors.fill: parent
                visible: !nameField.visible
                hoverEnabled: true
                cursorShape: Qt.IBeamCursor
                onDoubleClicked: {
                    nameField.text=root.documentName
                    nameField.visible=true
                    nameField.forceActiveFocus()
                    nameField.selectAll()
                }
                Controls.ToolTip.visible: containsMouse && visible
                Controls.ToolTip.delay: 550
                Controls.ToolTip.text: "双击重命名工程"
            }
            Rectangle {
                anchors.fill: parent
                visible: nameField.visible
                color: Theme.surface
                border.color: Theme.accent
                radius: 9
            }
            TextInput {
                id: nameField
                objectName: "projectNameEditor"
                Accessible.name: "工程名称"
                anchors.fill: parent
                anchors.margins: 7
                visible: false
                clip: true
                font: titleLabel.font
                color: Theme.ink
                verticalAlignment: TextInput.AlignVCenter
                selectByMouse: true
                maximumLength: 160
                function finish(commit) {
                    if (!visible) return
                    visible=false
                    if (commit && text.trim() && text.trim()!==root.documentName)
                        root.renameRequested(text.trim())
                }
                onAccepted: finish(true)
                onActiveFocusChanged: if (!activeFocus) finish(true)
                Keys.onEscapePressed: event => { finish(false); event.accepted=true }
            }
            Connections {
                target: root
                function onDocumentNameChanged() { nameField.finish(false) }
            }
        }
        IconButton {
            objectName: "deleteProjectButton"
            Layout.alignment: Qt.AlignVCenter
            icon: "trash"
            iconSize: 17
            iconColor: Theme.danger
            hoverColor: Theme.dangerTint
            tip: "删除工程"
            Accessible.role: Accessible.Button
            Accessible.name: tip
            Accessible.onPressAction: root.deleteClicked()
            onClicked: root.deleteClicked()
        }

        Sep { Layout.alignment: Qt.AlignVCenter }

        IconButton { Layout.alignment: Qt.AlignVCenter; icon: "undo-2"; enabled: root.canUndo; onClicked: root.undoClicked() }
        IconButton { Layout.alignment: Qt.AlignVCenter; icon: "redo-2"; enabled: root.canRedo; onClicked: root.redoClicked() }
    }
}
