import QtQuick
import QtQuick.Controls as Controls

Controls.Menu {
    property string symbol: ""
    property bool submenu: false

    popupType: Controls.Popup.Item
    margins: 8
    padding: 7
    cascade: true
    focus: true
    modal: !submenu
    dim: false
    overlap: 2

    background: Card {
        radius: 14
        stroke: Theme.divider
        elevation: 1.4
    }
    delegate: MenuEntry {}
}
