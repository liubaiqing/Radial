import QtQuick
import QtQuick.Window

TextInput {
    id: input
    property bool scrubEnabled: true
    property real scrubValue: Number(text)
    property real scrubStep: 1
    property real scrubMinimum: -1000000000
    property real scrubMaximum: 1000000000
    readonly property bool scrubbing: dragArea.adjusting
    signal scrubStarted()
    signal scrubbed(real value)
    signal scrubFinished(bool commit)

    MouseArea {
        id: dragArea
        anchors.fill: parent
        enabled: input.scrubEnabled && !input.readOnly
        acceptedButtons: Qt.LeftButton
        preventStealing: true
        cursorShape: adjusting ? Qt.SizeVerCursor : Qt.IBeamCursor
        pressAndHoldInterval: 280
        property bool adjusting: false
        property bool wasHeld: false
        property real scrubOriginY
        property real scrubBaseline
        property real lastScrubValue
        property Item focusBeforeScrub
        onPressed: mouse => {
            wasHeld = false
            scrubOriginY = mapToItem(null,mouse.x,mouse.y).y
        }
        onPressAndHold: {
            if (!isFinite(input.scrubValue)) return
            wasHeld = true
            focusBeforeScrub = input.Window.window ? input.Window.window.activeFocusItem : null
            forceActiveFocus()
            scrubBaseline = input.scrubValue
            lastScrubValue = scrubBaseline
            adjusting = true
            input.scrubStarted()
        }
        onPositionChanged: mouse => {
            if (!adjusting) return
            const delta = scrubOriginY - mapToItem(null,mouse.x,mouse.y).y
            const increments = Math.round(delta/4)
            const value = Math.max(input.scrubMinimum,Math.min(input.scrubMaximum,
                scrubBaseline + increments*input.scrubStep))
            if (value === lastScrubValue) return
            lastScrubValue = value
            input.scrubbed(value)
        }
        function finish(commit) {
            if (!adjusting) return
            adjusting = false
            input.scrubFinished(commit)
            if (focusBeforeScrub && focusBeforeScrub.visible) focusBeforeScrub.forceActiveFocus()
            else focus = false
            focusBeforeScrub = null
        }
        onReleased: finish(true)
        onCanceled: finish(false)
        Keys.onEscapePressed: event => { if (adjusting) { finish(false); event.accepted = true } }
        onClicked: mouse => {
            if (wasHeld) return
            const wasFocused = input.activeFocus
            input.forceActiveFocus()
            if (wasFocused) input.cursorPosition = input.positionAt(mouse.x)
        }
        onDoubleClicked: {
            if (!wasHeld) { input.forceActiveFocus(); input.selectAll() }
        }
    }
}
