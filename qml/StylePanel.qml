import QtQuick
import QtQuick.Layouts

Item {
    id: root
    height: content.implicitHeight + 12

    required property QtObject backend
    required property Item pickerHost
    readonly property alias colorPopup: picker
    property var info: ({})
    property var part: ({})
    property var stroke
    property int activeStrokePart: -1
    readonly property alias strokeButtons: strokePresets
    readonly property bool single: info.count === 1
    readonly property bool box: ["rect","ellipse"].includes(info.type) || !!info.clip?.length
    readonly property bool textObject: ["text","formula"].includes(info.type)
    readonly property bool hasNode: (part.node ?? -1) >= 0
    readonly property bool partStroke: !!part.style && !!stroke
    signal strokeEdited(var fields)
    signal strokePresetRequested(int part)
    signal strokeColorRequested()

    function adjust(target, fields) { backend.previewPropertyAdjustment(target,fields) }

    Connections {
        target: root.backend
        function onChanged() { if (root.visible) root.refresh() }
    }

    function constraintLabel(mode) {
        return ({parallel:"平行",perpendicular:"垂直",collinear:"共线",equalLength:"等长",
                 equalRadius:"等半径",concentric:"同心",clear:"解除"})[mode]
    }

    function refresh() { info = backend.selectionInfo() }

    function commit(fields) {
        if (!info.id) return
        backend.command({op:"selection.update", fields:fields})
        refresh()
    }

    function hexLabel(value) {
        return String(value ?? "#000000").replace(/^#[\da-f]{2}([\da-f]{6})$/i,"#$1").toUpperCase()
    }

    ColumnLayout {
        id: content
        width: parent.width
        spacing: 9

        Text {
            Layout.fillWidth: true
            text: root.single ? root.info.label || "" : (root.info.count || 0) + " 个图形"
            font.family: Theme.sans; font.pixelSize: 16; font.weight: Font.DemiBold
            color: Theme.ink; elide: Text.ElideRight
        }

        Label {
            Layout.fillWidth: true
            visible: (root.info.constraintOptions || []).length>0
            text: root.single ? "已约束 · "+(root.info.constraints || []).map(root.constraintLabel).join("、")
                              : "几何约束 · 上层跟随下层"
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 3
            visible: (root.info.constraintOptions || []).length>0
            Repeater {
                model: root.info.constraintOptions || []
                Action {
                    Layout.fillWidth: true
                    objectName: "constraint-"+modelData
                    text: root.constraintLabel(modelData)
                    onClicked: root.backend.command({op:"constraint",mode:modelData})
                }
            }
        }
        GridLayout {
            Layout.fillWidth: true
            columns: 4
            rowSpacing: 7
            columnSpacing: 9
            visible: root.single

            Label { text: "X" }
            Field {
                inputName: "objectXInput"
                value: Math.round(root.info.x ?? 0)
                onCommitted: v => root.commit({x:v})
                onPreviewed: v => root.adjust("object",{x:v})
            }
            Label { text: "Y" }
            Field {
                value: Math.round(root.info.y ?? 0)
                onCommitted: v => root.commit({y:v})
                onPreviewed: v => root.adjust("object",{y:v})
            }

            Label { visible: root.box; text: "宽" }
            Field {
                inputName: "objectWidthInput"
                visible: root.box; value: Number(root.info.w ?? 0).toFixed(1)
                onCommitted: v => root.commit({w:Math.max(1,v),sceneDimensions:true})
                scrubMinimum: 1
                onPreviewed: v => root.adjust("object",{w:v,sceneDimensions:true})
            }
            Label { visible: root.box; text: "高" }
            Field {
                visible: root.box; value: Number(root.info.h ?? 0).toFixed(1)
                onCommitted: v => root.commit({h:Math.max(1,v),sceneDimensions:true})
                scrubMinimum: 1
                onPreviewed: v => root.adjust("object",{h:v,sceneDimensions:true})
            }

            Label { text: "旋转（°）" }
            Field {
                inputName: "objectRotationInput"
                inputLabel: "旋转角度（度，逆时针为正）"
                value: Number(root.info.rotation ?? 0).toFixed(2)
                onCommitted: v => root.commit({rotation:v})
                onPreviewed: v => root.adjust("object",{rotation:v})
            }
            Label { visible: root.textObject || root.info.type === "symbol"; text: root.textObject ? "字号" : "尺寸" }
            Field {
                visible: root.textObject || root.info.type === "symbol"
                value: Number(root.info.size || 1).toFixed(2)
                onCommitted: v => root.commit({size:Math.max(0.01,v)})
                scrubStep: root.textObject ? 1 : .05
                scrubMinimum: .01
                onPreviewed: v => root.adjust("object",{size:v})
            }
        }

        RowLayout {
            Layout.fillWidth: true
            visible: root.single && (root.info.sides || 0) >= 3
            Label { text: "边数" }
            NumberField {
                objectName: "polygonSidesProperty"
                Layout.preferredWidth: 116
                from: 3; to: root.backend.maxPolygonSides
                fieldLabel: "正多边形边数"
                value: root.info.sides || 3
                onValueModified: root.commit({sides:value})
                onScrubStarted: root.backend.beginPropertyAdjustment()
                onScrubValue: value => root.adjust("object",{sides:value})
                onScrubFinished: keep => root.backend.finishPropertyAdjustment(keep)
            }
        }

        RowLayout {
            visible: root.single && root.textObject
            Layout.fillWidth: true
            Label { text: "内容" }
            Field {
                numeric: false
                value: root.info.text || ""
                onCommitted: v => root.commit({text:v})
            }
            Action {
                text: "公式"
                selected: root.info.type === "formula"
                onClicked: root.commit({mode:selected ? "text" : "formula"})
            }
        }

        Rule { visible: root.hasNode }
        Label {
            visible: root.hasNode
            heading: true
            text: "节点 P" + String((root.part.node ?? 0) + 1).padStart(2,"0")
        }
        GridLayout {
            visible: root.hasNode
            Layout.fillWidth: true
            columns: 4
            columnSpacing: 9
            Label { text: "X" }
            Field {
                value: Number(root.part.x ?? 0).toFixed(2)
                onCommitted: v => root.backend.editPart({x:v})
                onPreviewed: v => root.adjust("part",{x:v})
            }
            Label { text: "Y" }
            Field {
                value: Number(root.part.y ?? 0).toFixed(2)
                onCommitted: v => root.backend.editPart({y:v})
                onPreviewed: v => root.adjust("part",{y:v})
            }
        }
        RowLayout {
            visible: root.hasNode
            Layout.fillWidth: true
            Repeater {
                model: [["角点","corner"],["平滑","smooth"],["对称","symmetric"]]
                Action {
                    Layout.fillWidth: true
                    text: modelData[0]
                    enabled: index === 0 || !!root.part.pairedHandles
                    selected: (root.part.nodeMode || "corner") === modelData[1]
                    onClicked: root.backend.editPart({nodeMode:modelData[1]})
                }
            }
        }

        Rule {}
        Label {
            heading: true
            text: root.partStroke ? "描边 · 边 " + String(root.part.edge + 1).padStart(2,"0") :
                  root.textObject ? "文字颜色" : "描边"
        }
        StrokeButtons {
            id: strokePresets
            objectName: "propertyStrokeSelector"
            visible: !!root.stroke
            Layout.fillWidth: true
            Layout.preferredHeight: 34
            active: root.activeStrokePart
            onPicked: part => root.strokePresetRequested(part)
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 7
            Swatch {
                id: strokeSwatch
                objectName: "propertyStrokeColor"
                swatchColor: root.stroke?.stroke || root.info.strokeName || "#000000"
                label: root.textObject ? "文字颜色" : "描边颜色"
                onClicked: {
                    if (root.stroke) root.strokeColorRequested()
                    else root.chooseColor(strokeSwatch, "stroke")
                }
            }
            Field {
                numeric: false
                value: root.hexLabel(root.stroke?.stroke || root.info.strokeName)
                inputLabel: "颜色十六进制值"
                onCommitted: v => {
                    if (!/^#[0-9a-f]{6}$/i.test(v)) return
                    if (root.stroke) root.strokeEdited({stroke:v})
                    else root.commit({stroke:v})
                }
            }
            Label { visible: !!root.stroke; text: "不透明度" }
            NumberField {
                visible: !!root.stroke
                Layout.preferredWidth: 85
                fieldLabel: "描边不透明度（%）"
                leftPadding: 23; rightPadding: 23
                from: 0; to: 100
                value: Math.round((root.stroke?.opacity ?? 1)*100)
                onValueModified: root.strokeEdited({opacity:value/100})
                onScrubStarted: root.backend.beginPropertyAdjustment()
                onScrubValue: v => root.adjust(root.partStroke ? "part" : "outline",{opacity:v/100})
                onScrubFinished: keep => root.backend.finishPropertyAdjustment(keep)
            }
            Label { visible: !!root.stroke; text: "%" }
        }
        RowLayout {
            visible: !root.textObject
            Layout.fillWidth: true
            spacing: 9
            Label { text: "线宽（pt）" }
            Field {
                inputName: "objectStrokeWidthInput"
                value: Number((root.stroke?.width ?? root.info.width ?? 1.7)*0.75).toFixed(2)
                inputLabel: "线宽（pt）"
                scrubStep: .05
                scrubMinimum: 0
                scrubMaximum: root.stroke ? 192 : 30
                onCommitted: v => {
                    if (root.stroke) root.strokeEdited({width:v/0.75})
                    else root.commit({width:v/0.75})
                }
                onPreviewed: v => root.adjust(root.stroke ? (root.partStroke ? "part" : "outline") : "object",{width:v/0.75})
            }
            Label { text: "填充" }
            Swatch {
                id: fillSwatch
                swatchColor: root.info.hasFill ? root.info.fillName : "transparent"
                label: "填充颜色"
                onClicked: root.chooseColor(fillSwatch, "fill")
            }
        }

        Rule {}
        RowLayout {
            Layout.fillWidth: true
            visible: !!root.part.editablePath
            spacing: 4
            readonly property var edges: root.part.edges || []
            readonly property var edge: edges[root.part.edge]
            readonly property bool closed: edges.length>0 && edges[0].from===edges[edges.length-1].to
            function edit(action) {
                root.backend.command({op:"path.edit",id:root.part.id,action:action,
                                      node:root.part.node,edge:root.part.edge})
            }
            Action {
                text: root.hasNode ? "删除节点" : "插入中点"
                Layout.fillWidth: true
                enabled: root.hasNode || !!parent.edge
                onClicked: parent.edit(root.hasNode ? "remove" : "insert")
            }
            Action {
                visible: !root.hasNode && !!parent.edge
                Layout.fillWidth: true
                text: parent.edge?.curved ? "转直线" : "转曲线"
                onClicked: parent.edit(parent.edge.curved ? "line" : "curve")
            }
            Action {
                Layout.fillWidth: true
                text: "反向"
                onClicked: parent.edit("reverse")
            }
            Action {
                visible: root.hasNode && !parent.closed && parent.edges.length>1
                Layout.fillWidth: true
                text: "闭合"
                onClicked: root.backend.command({op:"path.join",id:root.part.id,node:parent.edges[0].from,
                    otherId:root.part.id,otherNode:parent.edges[parent.edges.length-1].to})
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 5
            Repeater {
                model: [["左对齐",{op:"align",axis:"left"}],["居中",{op:"align",axis:"center"}],
                        ["翻转",{op:"flip"}],["复制",{op:"selection.duplicate"}]]
                Action {
                    Layout.fillWidth: true
                    text: modelData[0]
                    onClicked: root.backend.command(modelData[1])
                }
            }
        }
    }

    function chooseColor(source, target) {
        picker.targetField = target
        const point = source.mapToItem(pickerHost,0,0)
        picker.x = Math.max(8,point.x-picker.width-10)
        picker.y = Math.max(8,Math.min(pickerHost.height-picker.height-8,point.y))
        const fallback = source.swatchColor.a ? source.swatchColor : Theme.artFill
        picker.begin(fallback,fallback.a)
    }

    ColorPicker {
        id: picker
        parent: root.pickerHost
        property string targetField: ""
        onPreviewStarted: root.backend.beginPropertyAdjustment()
        onColorPreviewed: (value,opacity) => {
            const fields = {}
            fields[targetField] = Qt.rgba(value.r,value.g,value.b,opacity).toString()
            root.adjust("object",fields)
        }
        onPreviewFinished: keep => root.backend.finishPropertyAdjustment(keep)
    }

    component Rule: Rectangle {
        Layout.fillWidth: true
        Layout.topMargin: 3
        implicitHeight: 1
        color: Theme.divider
    }

    component Label: Text {
        property bool heading: false
        color: heading ? Theme.ink : Theme.inkSoft
        font.family: Theme.sans
        font.pixelSize: heading ? 14 : 12
        font.weight: heading ? Font.DemiBold : Font.Normal
    }

    component Field: Rectangle {
        id: field
        Layout.fillWidth: true
        Layout.minimumWidth: 34
        implicitHeight: 29
        radius: 7
        color: entry.activeFocus ? Theme.surface : Theme.sector
        border.width: 1
        border.color: entry.activeFocus ? Theme.accent : Theme.divider
        property var value
        property string inputName: ""
        property string inputLabel: ""
        property bool numeric: true
        property real scrubStep: 1
        property real scrubMinimum: -1000000000
        property real scrubMaximum: 1000000000
        signal committed(var value)
        signal previewed(real value)
        NumericInput {
            id: entry
            objectName: field.inputName
            Accessible.name: field.inputLabel
            anchors.fill: parent
            anchors.leftMargin: 8
            anchors.rightMargin: 8
            verticalAlignment: TextInput.AlignVCenter
            clip: true
            text: field.value === undefined ? "" : String(field.value)
            font.family: field.numeric ? Theme.mono : Theme.sans
            font.pixelSize: 13
            color: Theme.ink
            selectByMouse: true
            scrubEnabled: field.numeric
            scrubValue: Number(field.value)
            scrubStep: field.scrubStep
            scrubMinimum: field.scrubMinimum
            scrubMaximum: field.scrubMaximum
            onScrubStarted: root.backend.beginPropertyAdjustment()
            onScrubbed: value => field.previewed(value)
            onScrubFinished: keep => root.backend.finishPropertyAdjustment(keep)
            selectionColor: Theme.sectorHot
            selectedTextColor: Theme.ink
            onEditingFinished: {
                const raw = text.trim()
                if (raw && raw !== String(field.value)) {
                    if (!field.numeric) field.committed(raw)
                    else if (isFinite(Number(raw))) field.committed(Number(raw))
                }
                text = Qt.binding(() => field.value === undefined ? "" : String(field.value))
            }
        }
    }

    component Swatch: Rectangle {
        id: swatch
        property color swatchColor
        property string label
        signal clicked()
        implicitWidth: 29; implicitHeight: 29
        radius: 8
        border.width: 1; border.color: Theme.divider
        color: swatchColor.a ? swatchColor : Theme.surface
        Accessible.role: Accessible.Button
        Accessible.name: label
        Accessible.onPressAction: clicked()
        Text {
            anchors.centerIn: parent
            visible: !swatch.swatchColor.a
            text: "／"; color: Theme.inkMuted; font.pixelSize: 13
        }
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        TapHandler { onTapped: swatch.clicked() }
    }

    component Action: Rectangle {
        id: action
        property string text
        property bool selected: false
        signal clicked()
        implicitWidth: actionLabel.implicitWidth + 14
        implicitHeight: 29
        radius: 7
        opacity: enabled ? 1 : 0.48
        color: selected ? Theme.helpChipBg : hover.hovered ? Theme.sector : "transparent"
        Accessible.role: Accessible.Button
        Accessible.name: text
        Accessible.onPressAction: if (enabled) clicked()
        Label { id: actionLabel; anchors.centerIn: parent; text: action.text }
        HoverHandler { id: hover; cursorShape: action.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor }
        TapHandler { onTapped: action.clicked() }
    }
}
