import QtQuick
import QtQuick.Layouts
import "HintRules.js" as Rules

// A single passive surface. Never take focus, pointer grabs or document ownership.
Item {
    id: host
    objectName: "contextHint"
    required property var app
    required property var board
    required property var ring
    required property var settingsSource
    required property var document
    required property var crop
    required property var layers
    required property var settingsPage
    required property var exportPage
    required property var dock
    required property var rail
    required property bool confirmation
    required property bool colorOpen
    required property bool strokeOpen
    required property bool boardMenu
    required property bool menuOpen
    required property bool searchEmpty
    required property bool fileDialog
    required property bool numericEditing
    property bool newcomer: false
    Component.onCompleted: {
        newcomer=!settingsSource.value("onboarding/ringShown",false)
        if(newcomer) settingsSource.setValue("onboarding/ringShown",true)
    }
    property bool settled: false
    property var hovered: null
    readonly property var field: app.activeFocusItem
    readonly property var reading: board.measurements
    readonly property bool typing: field && field.cursorPosition !== undefined && !field.readOnly
    readonly property var message: Rules.resolve(host)
    readonly property string scenario: message ? message[0] : ""
    readonly property bool result: scenario==="result"
    readonly property bool room: rightEdge-dock.x-dock.width>306
    readonly property real rightEdge: app.inspectorOpen ? rail.x-10 : parent.width-22
    width: Math.max(0,Math.min(344,rightEdge-16,room ? rightEdge-dock.x-dock.width-12 : rightEdge-16))
    height: Math.max(44,(result ? toast.implicitHeight : body.implicitHeight)+18)
    x: rightEdge-width
    y: room ? dock.y+(dock.height-height)/2 : dock.y-height-12
    z: 120
    enabled: false
    visible: !!message && !fileDialog && width>125
    function moved() {
        hovered=null
        settled=false
        dwell.restart()
    }
    function dismiss() {
        newcomer=false
        hovered=null
        settled=false
        dwell.stop()
    }
    Timer {
        id: dwell
        interval: 450
        onTriggered: {
            // The window overlay also contains input-transparent items covering the workspace.
            // Traverse only visible branches under the pointer, in reverse sibling order.
            function findHint(item) {
                if(!item.visible || !item.enabled || item===host) return null
                const p=item.mapFromItem(host.parent,host.app.cursorPos.x,host.app.cursorPos.y)
                if(!item.contains(p)) return null
                const children=item.children
                for(let i=children.length-1;i>=0;--i) {
                    const child=findHint(children[i])
                    if(child) return child
                }
                return (item.objectName || item.tip || item.shortcut || item.scrubEnabled) && Rules.hover(host,item) ? item : null
            }
            const candidate=findHint(host.app.contentItem)
            host.settled=!candidate
            host.hovered=candidate
        }
    }
    Timer { running: true; interval: 5200; onTriggered: host.newcomer=false }
    Connections {
        target: host.app
        function onCursorPosChanged() { host.moved() }
        function onActiveChanged() { host.dismiss() }
        function onCurrentToolChanged() { host.dismiss() }
        function onHeldModifiersChanged() { host.dismiss() }
    }
    Connections {
        target: host.document
        function onDocumentReplaced() { host.dismiss() }
    }
    Rectangle {
        anchors.fill: parent
        radius: 17
        color: host.result ? Theme.toastBackground : Theme.surface
        border.color: Theme.divider
    }
    RowLayout {
        objectName: "modifierHint"
        visible: !host.result && !!host.message
        anchors.fill: parent
        anchors.margins: 9
        spacing: 8
        Rectangle {
            Layout.preferredWidth: Math.min(keycap.implicitWidth+14,host.width*.38)
            Layout.preferredHeight: 24
            color: Theme.sector
            radius: 7
            Text {
                id: keycap
                anchors.fill: parent
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                text: host.message ? host.message[1] : ""
                font.family: Theme.sans
                font.pixelSize: 12
                minimumPixelSize: 10
                fontSizeMode: Text.HorizontalFit
                elide: Text.ElideRight
                color: Theme.ink
            }
        }
        Text {
            id: body
            objectName: "modifierHintText"
            Layout.fillWidth: true
            text: host.message ? host.message[2] : ""
            wrapMode: Text.WrapAnywhere
            maximumLineCount: 2
            elide: Text.ElideRight
            font.family: Theme.sans
            font.pixelSize: 13
            color: Theme.inkSoft
        }
    }
    Text {
        id: toast
        objectName: "operationToastText"
        visible: host.result
        width: parent.width-24
        anchors.centerIn: parent
        horizontalAlignment: Text.AlignHCenter
        text: host.app.showHint
        wrapMode: Text.WrapAnywhere
        maximumLineCount: 2
        elide: Text.ElideRight
        font.family: Theme.sans
        font.pixelSize: 14
        font.weight: Font.DemiBold
        color: Theme.labelSoft
    }
}
