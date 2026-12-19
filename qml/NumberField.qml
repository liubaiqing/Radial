import QtQuick
import QtQuick.Controls as C

C.SpinBox {
    id: control
    property string fieldLabel
    property bool mixedValue:false
    signal scrubStarted()
    signal scrubValue(int value)
    signal scrubFinished(bool commit)
    Accessible.name: fieldLabel
    implicitWidth: 140
    implicitHeight: Theme.controlHeight
    leftPadding: 32
    rightPadding: 32
    editable: true
    background: Rectangle {
        radius: height/2; color: Theme.sector
        border.color: control.activeFocus || field.activeFocus ? Theme.accent : Theme.divider
    }
    contentItem: NumericInput {
        id: field
        text: control.mixedValue && !activeFocus ? "多种" : control.displayText; readOnly: !control.editable
        selectByMouse: true; validator: control.validator
        horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
        font.family: Theme.mono; font.pixelSize: Theme.labelSize; color: Theme.ink
        selectionColor: Theme.sectorHot; selectedTextColor: Theme.ink
        scrubValue: control.value
        scrubStep: control.stepSize
        scrubMinimum: Math.min(control.from,control.to)
        scrubMaximum: Math.max(control.from,control.to)
        onScrubStarted: control.scrubStarted()
        onScrubbed: value => control.scrubValue(value)
        onScrubFinished: commit => control.scrubFinished(commit)
    }
    component Step: Rectangle {
        property string symbol
        property bool pressed
        width: 28; height: 26; y: (control.height-height)/2; radius: height/2
        color: pressed ? Theme.sectorHot : "transparent"
        Text { anchors.centerIn: parent; text: parent.symbol; color: parent.enabled ? Theme.ink : Theme.inkMuted; font.pixelSize: 17 }
    }
    down.indicator: Step { x: 3; symbol: "−"; pressed: control.down.pressed }
    up.indicator: Step { x: control.width-width-3; symbol: "+"; pressed: control.up.pressed }
}
