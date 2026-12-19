import QtQuick
import QtQuick.Controls as C

Card {
    id: root
    property var config: ({})
    signal commit(var fields)
    signal adjustmentStarted()
    signal adjustmentPreview(var fields)
    signal adjustmentFinished(bool keep)
    readonly property real widthPt: (config.width ?? 1.0666667)*0.75
    property int mode: 1
    property bool bodyOnly: false
    onBodyOnlyChanged: if(bodyOnly) mode=1
    radius: 18
    stroke: Theme.divider
    width: 412
    implicitHeight: mode === 1 ? 372 : 478
    height: implicitHeight

    function differs(key) { return !!config.mixed?.[key] }
    readonly property string widthText: differs("width") ? "多种" : widthPt.toFixed(2)
    readonly property string side: mode === 0 ? "start" : "end"
    readonly property var headStyles: ["none","stealth","latex","triangle","triangleOpen","hook","diamond","diamondOpen","square","squareOpen","circle","circleOpen","bar"]
    readonly property var dashStyles: ["none","solid","dot","dense","dash","loose","dashdot","dashdotdot","double"]
    readonly property var lengths: [6,9,13,17,22,28]
    readonly property var widths: [3,5,7,10,14,18]

    component Sample: Rectangle {
        id: sample
        property string kind
        property string value
        property bool chosen
        property bool mirrored
        property real sw: 10
        property real sh: 6
        signal picked()
        radius: 7
        color: chosen ? Theme.sectorHot : hover.hovered ? Theme.helpChipBg : Theme.sector
        border.color: chosen ? Theme.toolbarBadge : "transparent"
        Accessible.role: Accessible.Button
        Accessible.name: value
        C.ToolTip.visible: hover.hovered && value.length > 0
        C.ToolTip.text: value
        C.ToolTip.delay: 500
        HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
        TapHandler { onTapped: sample.picked() }
        Canvas {
                readonly property color sampleInk: Theme.ink
                onSampleInkChanged: requestPaint()
            id: paint
            anchors.fill: parent
            onPaint: {
                const c=getContext("2d")
                c.reset()
                c.translate(width/2,height/2)
                c.strokeStyle=sampleInk
                c.fillStyle=sampleInk
                c.lineWidth=2
                if (sample.kind==="size") {
                    c.fillRect(-sample.sw/2,-sample.sh/2,sample.sw,sample.sh)
                    return
                }
                const name=sample.value
                if (sample.kind==="arrow") {
                    if (sample.mirrored) c.scale(-1,1)
                    const tip=17
                    const end=["circle","circleOpen","square","squareOpen","diamond","diamondOpen"].includes(name)?6:tip
                    c.beginPath();c.moveTo(-17,0);c.lineTo(end,0);c.stroke()
                    if (name==="none") return
                    c.beginPath()
                    if (name.startsWith("circle")) c.arc(12,0,5,0,2*Math.PI)
                    else if (name.startsWith("square")) c.rect(7,-5,10,10)
                    else if (name.startsWith("diamond")) {
                        c.moveTo(7,0);c.lineTo(12,-5);c.lineTo(17,0);c.lineTo(12,5);c.closePath()
                    } else if (name==="bar") { c.moveTo(16,-6);c.lineTo(16,6) }
                    else {
                        c.moveTo(5,-5);c.lineTo(tip,0);c.lineTo(5,5)
                        if (name==="stealth") c.lineTo(9,0)
                        if (name==="latex") c.quadraticCurveTo(10,0,5,-5)
                        if (name!=="hook") c.closePath()
                    }
                    if (name.endsWith("Open") || name==="bar" || name==="hook") c.stroke()
                    else c.fill()
                    return
                }
                if (sample.kind==="cap") {
                    c.lineWidth=8;c.lineCap=name
                } else if (name==="none") {
                    c.strokeStyle=Theme.warning
                    c.beginPath();c.arc(0,0,6,0,2*Math.PI);c.moveTo(-4,4);c.lineTo(4,-4);c.stroke()
                    return
                } else {
                    const presets={dot:[0.5,4],dense:[4,3],dash:[8,4],loose:[10,8],dashdot:[9,4,1,4],dashdotdot:[9,4,1,4,1,4]}
                    c.setLineDash(presets[name] || [])
                }
                const length=Math.min(width/2-12,44)
                c.beginPath();c.moveTo(-length,name==="double"?-2:0);c.lineTo(length,name==="double"?-2:0)
                if (name==="double"){c.moveTo(-length,2);c.lineTo(length,2)}
                c.stroke()
            }
        }
        onValueChanged: paint.requestPaint()
        onMirroredChanged: paint.requestPaint()
        onSwChanged: paint.requestPaint()
        onShChanged: paint.requestPaint()
    }

    Column {
        anchors.fill: parent
        anchors.margins: 14
        spacing: 9
        StrokeButtons {
            bodyOnly: root.bodyOnly
            width: parent.width
            active: root.mode
            onPicked: i => root.mode=i
        }
        Column {
            width: parent.width
            spacing: 9
            visible: root.mode===1
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: 8
                Rectangle {
                    width: 116
                    height: 34
                    color: Theme.sector; radius: 8
                    border.color: widthInput.activeFocus ? Theme.accent : Theme.divider
                    NumericInput {
                        id: widthInput
                        objectName: "strokeWidthInput"
                        anchors.fill: parent; anchors.leftMargin: 9; anchors.rightMargin: 9
                        verticalAlignment: TextInput.AlignVCenter
                        selectByMouse: true
                        text: root.widthText
                        color: Theme.ink
                        font.family: Theme.mono
                        font.pixelSize: 13
                        validator: DoubleValidator { bottom: 0; top: 192; decimals: 2; notation: DoubleValidator.StandardNotation }
                        scrubValue: root.widthPt
                        scrubStep: .05; scrubMinimum: 0; scrubMaximum: 192
                        onEditingFinished: {
                            if (acceptableInput && text !== root.widthText)
                                root.commit({width:Number(text)/.75})
                            text = Qt.binding(() => root.widthText)
                        }
                        onScrubStarted: root.adjustmentStarted()
                        onScrubbed: value => root.adjustmentPreview({width:value/.75})
                        onScrubFinished: keep => root.adjustmentFinished(keep)
                    }
                }
                Text { text: "pt"; color: Theme.inkSoft; font.family: Theme.mono; anchors.verticalCenter: parent.verticalCenter }
            }
            C.Slider {
                id: slider
                objectName: "strokeWidthSlider"
                width: parent.width
                from: 0.1; to: 8
                value: root.widthPt
                onPressedChanged: {
                    if (pressed) root.adjustmentStarted()
                    else root.adjustmentFinished(true)
                }
                onMoved: {
                    if (pressed) root.adjustmentPreview({width:value/.75})
                    else root.commit({width:value/.75})
                }
                Keys.onEscapePressed: event => {
                    if (pressed) {
                        root.adjustmentFinished(false)
                        event.accepted = true
                    }
                }
                background: Rectangle { x: slider.leftPadding; y: slider.height/2-2; width: slider.availableWidth; height: 4; radius: 2; color: Theme.divider }
                handle: Rectangle { opacity: root.differs("width") ? 0 : 1; width: 14; height: 14; radius: 7; x: slider.leftPadding+slider.visualPosition*(slider.availableWidth-width); y:(slider.height-height)/2; color: Theme.accent }
            }
            Grid {
                columns: 3
                spacing: 7
                Repeater {
                    model: root.dashStyles
                    Sample { width: 123; height: 36; kind: "dash"; value: modelData; chosen: !root.differs("pattern") && (root.config.pattern || "solid")===value; onPicked: root.commit({pattern:value}) }
                }
            }
            Rectangle { width: parent.width; height: 1; color: Theme.divider }
            Row {
                spacing: 7
                Repeater {
                    model: ["butt","round","square"]
                    Sample { width: 123; height: 36; kind: "cap"; value: modelData; chosen: !root.differs("cap") && (root.config.cap || "butt")===value; onPicked: root.commit({cap:value}) }
                }
            }
        }
        Column {
            width: parent.width
            spacing: 7
            visible: root.mode!==1
            Grid {
                columns: 7
                spacing: 5
                Repeater {
                    model: root.headStyles
                    Sample {
                        width: 50; height: 38; kind: "arrow"; value: modelData; mirrored:root.mode===0
                        chosen: !root.differs(root.side) && (root.config[root.side] || "none")===value
                        onPicked: { const fields={};fields[root.side]=value;root.commit(fields) }
                    }
                }
            }
            Rectangle { width: parent.width; height: 1; color: Theme.divider }
            Text { text: "底宽 ↓                                      中轴长度 →"; font.family: Theme.sans; font.pixelSize: 12; color: Theme.inkSoft }
            Grid {
                columns: 6
                spacing: 6
                Repeater {
                    model: 36
                    Sample {
                        width: 58; height: 37; kind: "size"
                        readonly property real length: root.lengths[index%6]
                        readonly property real breadth: root.widths[Math.floor(index/6)]
                        value: length+" × "+breadth
                        sw: 8+index%6*6
                        sh: 5+Math.floor(index/6)*3
                        chosen: !root.differs(root.side+"Length") && !root.differs(root.side+"Width") && (root.config[root.side+"Length"] ?? 10)===length && (root.config[root.side+"Width"] ?? 7)===breadth
                        onPicked: {
                            const fields={}
                            if ((root.config[root.side] || "none")==="none") fields[root.side]="triangle"
                            fields[root.side+"Length"]=length
                            fields[root.side+"Width"]=breadth
                            root.commit(fields)
                        }
                    }
                }
            }
        }
    }
}
