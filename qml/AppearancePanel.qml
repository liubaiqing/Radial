import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts

ColumnLayout {
    id: panel
    required property QtObject settings
    spacing: 12
    readonly property string activeKey: ThemeCatalog.effective(settings.theme,ThemeCatalog.systemDark)
    readonly property var active: ThemeCatalog.entries.find(t=>t.key===activeKey)

    RowLayout {
        Layout.fillWidth: true
        Text {
            text: "界面主题"
            font.family: Theme.sans
            font.pixelSize: 19
            font.weight: Font.DemiBold
            color: Theme.ink
        }
        Item { Layout.fillWidth: true }
        Text {
            text: panel.active.label + (panel.active.dark ? " · 深色" : " · 浅色")
            font.family: Theme.sans
            font.pixelSize: 13
            color: Theme.inkSoft
        }
    }
    Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.divider }
    PreferenceSwitch {
        objectName: "theme-system"
        text: "跟随系统外观"
        Layout.fillWidth: true
        checked: panel.settings.theme==="system"
        onToggled: panel.settings.theme=checked ? "system" : panel.activeKey
    }
    GridLayout {
        Layout.fillWidth: true
        columns: 3
        rowSpacing: 10
        columnSpacing: 10
        Repeater {
            model: ThemeCatalog.entries
            Controls.AbstractButton {
                id: tile
                required property var modelData
                readonly property var swatch: modelData
                readonly property bool chosen: panel.activeKey===swatch.key
                objectName: "theme-"+swatch.key
                text: swatch.label
                Accessible.name: text + (swatch.dark ? "，深色" : "，浅色")
                Accessible.checked: chosen
                Layout.fillWidth: true
                Layout.preferredWidth: 140
                Layout.preferredHeight: 102
                hoverEnabled: true
                onClicked: panel.settings.theme=swatch.key
                background: Rectangle {
                    color: tile.chosen ? Theme.helpChipBg : tile.hovered ? Theme.sector : Theme.surface
                    radius: 14
                    border.width: tile.chosen || tile.visualFocus ? 2 : 1
                    border.color: tile.chosen || tile.visualFocus ? Theme.accent : Theme.divider
                }
                contentItem: Item {
                    Rectangle {
                        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 6 }
                        height: 58
                        radius: 9
                        color: tile.swatch.workspace
                        Rectangle {
                            x: 9; y: 9; width: 13; height: 40; radius: 7
                            color: tile.swatch.surface
                            Column {
                                anchors.centerIn: parent
                                spacing: 4
                                Repeater {
                                    model: 3
                                    Rectangle {
                                        required property int index
                                        width: 5; height: 5; radius: 3
                                        color: index===0 ? tile.swatch.accent : tile.swatch.ink
                                        opacity: index===0 ? 1 : .45
                                    }
                                }
                            }
                        }
                        Item {
                            anchors.centerIn: parent
                            width: 48; height: 48
                            Repeater {
                                model: 8
                                Item {
                                    required property int index
                                    anchors.fill: parent
                                    rotation: index*45
                                    Rectangle {
                                        width: 11; height: 13; radius: 4
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        y: index===1 ? -1 : 1
                                        color: index===1 ? tile.swatch.accent : tile.swatch.surface
                                    }
                                }
                            }
                            Rectangle {
                                anchors.centerIn: parent
                                width: 15; height: 15; radius: 8
                                color: tile.swatch.ink
                                Rectangle { anchors.centerIn: parent; width: 5; height: 5; radius: 3; color: tile.swatch.workspace }
                            }
                        }
                    }
                    RowLayout {
                        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: 10; rightMargin: 10; bottomMargin: 7 }
                        Text {
                            text: tile.text
                            font.family: Theme.sans
                            font.pixelSize: 14
                            font.weight: tile.chosen ? Font.DemiBold : Font.Normal
                            color: Theme.ink
                        }
                        Item { Layout.fillWidth: true }
                        Text {
                            text: tile.chosen ? "✓" : tile.swatch.dark ? "深" : "浅"
                            color: tile.chosen ? Theme.accent : Theme.inkSoft
                            font.pixelSize: tile.chosen ? 16 : 11
                        }
                    }
                }
            }
        }
    }
    Text {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        text: panel.settings.theme==="system" ? "浅色使用鸢尾，深色使用暮紫。点击色卡可固定主题。" : "画布始终为白色，主题不会改变作品和导出颜色。"
        color: Theme.inkSoft
        font.family: Theme.sans
        font.pixelSize: 12
    }
    Item { Layout.fillHeight: true }
}
