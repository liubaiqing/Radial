import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls

Controls.MenuItem {
    id: row
    objectName: subMenu ? subMenu.objectName + "Entry" : ""
    property string symbol: subMenu ? subMenu.symbol : ""
    property string shortcut: ""
    property bool destructive: false
    property bool selectionHeading: false
    property bool currentChoice: false
    property string detail: ""
    implicitHeight: Math.ceil((detail.length > 0 ? 48 : Theme.controlHeight)*Theme.textScale)
    Accessible.description: detail || shortcut
    Controls.ToolTip.text: detail || text
    Controls.ToolTip.delay: 500
    Controls.ToolTip.visible: highlighted && !!detail && visible
    padding: 6
    leftPadding: 9
    rightPadding: 9
    font.family: Theme.sans
    font.pixelSize: Math.round(13*Theme.textScale)
    background: Rectangle {
        radius: 7
        color: row.enabled && row.highlighted ? Theme.helpChipBg
              : row.currentChoice ? Theme.sector : "transparent"
    }
    arrow: null
    contentItem: RowLayout {
        spacing: 9
        Icon {
            name: row.symbol
            Layout.preferredWidth: 16
            Layout.preferredHeight: 16
            color: row.enabled ? Theme.gestureIcon : Theme.inkMuted
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            Text {
                Layout.fillWidth: true
                text: row.text
                font: row.font
                color: row.destructive ? Theme.dangerText : row.currentChoice ? Theme.helpChipInk : Theme.ink
                opacity: row.enabled || row.selectionHeading ? 1 : 0.45
                elide: Text.ElideMiddle
            }
            Text {
                Layout.fillWidth: true
                visible: text.length > 0
                text: row.detail
                font.family: Theme.sans
                font.pixelSize: Math.round(11*Theme.textScale)
                color: Theme.inkSoft
                elide: Text.ElideMiddle
            }
        }
        Text {
            visible: text.length > 0
            text: row.subMenu ? "›" : row.shortcut
            font.family: Theme.mono
            font.pixelSize: 11
            color: Theme.inkSoft
            opacity: row.enabled ? 1 : 0.45
        }
    }
}
