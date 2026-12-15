import QtQuick
import QtQuick.Layouts
import QtQml.Models
import QtQuick.Controls as Controls

Card {
    id: root
    width: 247
    height: 48
    radius: 24
    stroke: Theme.railBorder

    property int boardCount: 1
    property int activeBoard: 0
    readonly property bool menuOpen: boardMenu.visible
    signal chooseBoard(int index)
    signal addClicked()
    signal deleteClicked()
    signal menuClosed()

    function openMenu() {
        boardMenu.popup(root.parent, Qt.point(root.x, root.y - boardMenu.height - 8));
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 10
        spacing: 8
        Icon {
            Layout.preferredWidth: 16
            Layout.preferredHeight: 16
            name: "panels-top-left"
            color: Theme.inkSoft
        }
        Controls.Button {
            id: switcher
            objectName: "boardSwitcher"
            Layout.fillWidth: true
            implicitHeight: 30
            padding: 7
            text: "画板 " + (root.activeBoard + 1)
            Accessible.name: "切换画板，当前为" + text
            onClicked: root.menuOpen ? boardMenu.close() : root.openMenu()
            background: Rectangle {
                radius: height / 2
                color: switcher.hovered || root.menuOpen ? Theme.sector : "transparent"
                border.color: switcher.visualFocus ? Theme.accent : "transparent"
            }
            contentItem: RowLayout {
                spacing: 7
                Text {
                    Layout.fillWidth: true
                    text: switcher.text
                    font.family: Theme.sans
                    font.pixelSize: 13
                    color: Theme.ink
                    elide: Text.ElideRight
                }
                Icon {
                    Layout.preferredWidth: 12
                    Layout.preferredHeight: 12
                    name: "chevron-down"
                    rotation: 180
                    color: Theme.inkSoft
                }
            }
            HoverHandler { cursorShape: Qt.PointingHandCursor }
        }
        IconButton {
            objectName: "deleteBoardButton"
            Layout.alignment: Qt.AlignVCenter
            icon: "trash"
            iconSize: 16
            size: 30
            iconColor: Theme.danger
            hoverColor: Theme.dangerTint
            tip: "删除当前画板"
            Accessible.role: Accessible.Button
            Accessible.name: tip
            Accessible.onPressAction: root.deleteClicked()
            onClicked: root.deleteClicked()
        }
        Sep { Layout.alignment: Qt.AlignVCenter }
        IconButton {
            objectName: "addBoardButton"
            Layout.alignment: Qt.AlignVCenter
            icon: "plus"
            iconSize: 17
            onClicked: root.addClicked()
        }
    }

    TraceMenu {
        id: boardMenu
        objectName: "boardSwitchMenu"
        parent: root.parent
        width: root.width
        height: Math.min(root.boardCount * Theme.controlHeight + 2 * padding,
                         Math.max(1, root.y - 2 * margins))

        onOpened: contentItem.positionViewAtIndex(root.activeBoard, ListView.Contain)
        onClosed: root.menuClosed()

        Instantiator {
            model: root.boardCount
            delegate: MenuEntry {
                required property int index
                objectName: "boardChoice-" + index
                text: "画板 " + (index + 1)
                symbol: currentChoice ? "check" : ""
                currentChoice: index === root.activeBoard
                Accessible.description: currentChoice ? "当前画板" : ""
                onTriggered: root.chooseBoard(index)
            }
            onObjectAdded: (index, item) => boardMenu.insertItem(index, item)
            onObjectRemoved: (index, item) => boardMenu.removeItem(item)
        }
    }
}
