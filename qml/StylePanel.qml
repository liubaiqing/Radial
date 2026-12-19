import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls

Item {
    id: root
    height: content.implicitHeight + 12

    required property QtObject backend
    required property Item pickerHost
    readonly property alias colorPopup: picker
    property var info: ({})
    property bool ratioLocked: false
    readonly property bool useLast: backend.alignLast && !!info.anchorId && !!info.canAlign
    function resizeFields(axis,v) {
        const f={sceneDimensions:true,lockRatio:ratioLocked}
        f[axis]=Math.max(1,v)
        return f
    }
    property var part: ({})
    property var stroke
    property int activeStrokePart: -1
    readonly property alias strokeButtons: strokePresets
    readonly property bool single: info.count === 1
    readonly property bool box: ["rect","ellipse"].includes(info.type) || !!info.clip?.length
    readonly property bool circle: !!info.proportional && info.shape==="标准圆形" && !info.clip?.length
    readonly property bool textObject: ["text","formula"].includes(info.type)
    readonly property bool hasNode: (part.node ?? -1) >= 0
    readonly property bool partStroke: !hasNode && !!part.style && !!stroke
    readonly property bool whole: !hasNode && !partStroke
    readonly property bool multiple: info.count > 1
    readonly property bool showStroke: (!whole || info.commonStroke!==false) && !hasNode && (partStroke ?
        stroke.pattern !== "none" && stroke.width > 0 : textObject || !!info.hasStroke)
    readonly property bool mixed: whole && !!info.mixedStroke
    function differs(key) { return whole && !!info.mixedFields?.[key] }
    signal operationPreview(string mode)
    signal revealAction(Item action)
    readonly property bool narrow: width < 305*Theme.textScale
    function focusFirstAction(current=null,step=1) {
        const available=[]
        function visit(item) {
            if (!item.visible || !item.enabled) return
            if (item.inspectorAction) available.push(item)
            else for (const child of item.children) visit(child)
        }
        visit(content)
        if (!available.length) return
        const next=(available.indexOf(current)+step+available.length)%available.length
        available[next].forceActiveFocus(Qt.TabFocusReason)
    }
    signal revealGroup(string groupId)
    signal repeatRequested()
    signal wholeRequested()
    signal strokeEdited(var fields)
    signal strokePresetRequested(int part)
    signal strokeColorRequested()

    function adjust(target, fields) { backend.previewPropertyAdjustment(target,fields) }

    Connections {
        target: root.backend
        function onChanged() { if (root.visible) root.refresh() }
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

        Label {
            visible: root.whole && root.single && (root.info.pathNodeCount || 0)>2
            text:(root.info.closedContour ? "闭合路径" : "开放路径")+" · "+(root.info.pathNodeCount || 0)+" 个节点"
        }
        Text {
            Layout.fillWidth: true
            text: root.single ? root.info.label || "" : (root.info.count || 0) + " 个图形"
            font.family: Theme.sans; font.pixelSize: 16; font.weight: Font.DemiBold
            color: Theme.ink; elide: Text.ElideRight
        }

        RowLayout {
            visible: root.whole && !!root.info.group
            Layout.fillWidth:true
            Action {
                objectName:"showGroupMembers"
                text:"查看组内图层"
                selected:true
                onClicked:root.revealGroup(root.info.group)
            }
            Action {
                objectName:"selectParentGroup"
                text:"选择所在组"
                onClicked:root.backend.selectLayers([root.info.group])
            }
        }
        Label {
            visible: root.whole && root.multiple
            heading:true
            text:"选区位置与大小"
        }
        GridLayout {
            visible:root.whole && root.multiple
            columns:2
            Layout.fillWidth:true
            Repeater {
                model:[["X","x"],["Y","y"],["宽","w"],["高","h"]]
                RowLayout {
                    id: frameRow
                    Layout.fillWidth:true
                    readonly property string fieldKey:modelData[1]
                    function fields(v) {
                        const f={lockRatio:root.ratioLocked}
                        f[fieldKey]=v
                        return {frame:f}
                    }
                    Label { text:modelData[0] }
                    Field {
                        inputName:"frame-"+frameRow.fieldKey
                        value:Number(root.info.frame?.[frameRow.fieldKey] ?? 0).toFixed(2)
                        scrubMinimum:index>=2 ? 0.01 : -100000000
                        onCommitted:v=>root.commit(frameRow.fields(v))
                        onPreviewed:v=>root.adjust("object",frameRow.fields(v))
                    }
                }
            }
        }
        Action {
            visible:root.whole && (root.multiple || (root.box && !root.info.proportional))
            Layout.fillWidth:true
            text:root.ratioLocked ? "宽高比例已锁定" : "锁定宽高比例"
            selected:root.ratioLocked
            onClicked:root.ratioLocked=!root.ratioLocked
        }
        Label {
            visible: root.whole && root.single
            heading: true
            text: root.info.lineParameters ? "端点与方向 · 固定起点调长短和方向" : root.info.proportional ? "位置与大小 · 锁定比例" : "位置与大小"
        }
        GridLayout {
            Layout.fillWidth:true
            visible:root.whole && !!root.info.lineParameters
            columns:2
            columnSpacing:10
            rowSpacing:7
            Repeater {
                model:[["起点 X","startX"],["起点 Y","startY"],["终点 X","endX"],
                       ["终点 Y","endY"],["长度","length"],["方向 °","angle"]]
                RowLayout {
                    id:lineRow
                    Layout.fillWidth:true
                    readonly property string keyName:modelData[1]
                    function change(v) {
                        const values={}
                        values[keyName]=v
                        return {lineParameters:values}
                    }
                    Label { text:modelData[0]; Layout.preferredWidth:43 }
                    Field {
                        inputName:"line-"+lineRow.keyName
                        inputLabel:modelData[0]
                        value:Number((root.info.lineParameters || {})[lineRow.keyName] ?? 0).toFixed(2)
                        scrubMinimum:lineRow.keyName==="length" ? 0.01 : -1000000000
                        onCommitted:v=>root.commit(lineRow.change(v))
                        onPreviewed:v=>root.adjust("object",lineRow.change(v))
                    }
                }
            }
        }
        GridLayout {
            Layout.fillWidth: true
            columns: 4
            rowSpacing: 7
            columnSpacing: 9
            visible: root.whole && root.single && !root.info.lineParameters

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

            Label { visible: root.box; text: root.circle ? "直径" : "宽" }
            Field {
                inputName: "objectWidthInput"
                visible: root.box; value: Number(root.info.w ?? 0).toFixed(1)
                onCommitted: v => root.commit(root.resizeFields("w",v))
                scrubMinimum: 1
                onPreviewed: v => root.adjust("object",root.resizeFields("w",v))
            }
            Label { visible: root.box; text: root.circle ? "半径" : "高" }
            Field {
                visible: root.box; value: Number((root.info.h ?? 0)/(root.circle ? 2 : 1)).toFixed(1)
                onCommitted: v => root.commit(root.resizeFields("h",root.circle ? 2*v : v))
                scrubMinimum: 1
                onPreviewed: v => root.adjust("object",root.resizeFields("h",root.circle ? 2*v : v))
            }

            Label { text: "旋转（°）" }
            Field {
                inputName: "objectRotationInput"
                inputLabel: "旋转角度（度，逆时针为正）"
                value: Number(root.info.rotation ?? 0).toFixed(2)
                onCommitted: v => root.commit({rotation:v})
                onPreviewed: v => root.adjust("object",{rotation:v})
            }
            Label { visible: root.textObject || root.info.type === "symbol"; text: root.textObject ? "字号" : "倍率" }
            Field {
                visible: root.textObject || root.info.type === "symbol"
                value: Number(root.info.size || 1).toFixed(2)
                onCommitted: v => root.commit({size:Math.max(0.01,v)})
                scrubStep: root.textObject ? 1 : .05
                scrubMinimum: .01
                onPreviewed: v => root.adjust("object",{size:v})
            }
        }

        ColumnLayout {
            visible:root.whole && root.single && root.info.type==="symbol" && root.info.symbolWidth>0 && root.info.symbolHeight>0
            Layout.fillWidth:true
            Label { heading:true; text:"元件尺寸 · 等比调整" }
            RowLayout {
                Layout.fillWidth:true
                Repeater {
                    model:[["宽","symbolWidth"],["高","symbolHeight"]]
                    RowLayout {
                        id: symbolDimension
                        required property var modelData
                        readonly property real extent: Number(root.info[modelData[1]] || 0)
                        readonly property real base: extent / (root.info.size || 1)
                        function scale(v) { return {size:Math.max(.01,v/base)} }
                        Layout.fillWidth:true
                        Label { text:symbolDimension.modelData[0] }
                        Field {
                            inputName:symbolDimension.modelData[1]
                            value:symbolDimension.extent.toFixed(2)
                            scrubMinimum:.01
                            onCommitted:v=>{ if (symbolDimension.base>0) root.commit(symbolDimension.scale(v)) }
                            onPreviewed:v=>{ if (symbolDimension.base>0) root.adjust("object",symbolDimension.scale(v)) }
                        }
                    }
                }
            }
            Action { text:"恢复默认倍率"; onClicked:root.commit({size:1}) }
        }
        RowLayout {
            Layout.fillWidth: true
            visible: root.whole && root.single && (root.info.sides || 0) >= 3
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
            visible:root.whole && root.single && !!root.info.canRound
            Layout.fillWidth:true
            Label { text:"圆角半径 (px)" }
            Field {
                inputName:"cornerRadius"
                value:Number(((root.info.cornerRadius ?? 0)*1).toFixed(2))
                scrubMinimum:0
                scrubMaximum:1000000
                scrubStep:1
                onCommitted:v=>root.commit({cornerRadius:v/1})
                onPreviewed:v=>root.adjust("object",{cornerRadius:v/1})
            }
        }
        RowLayout {
            visible: root.whole && root.single && root.textObject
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

        RowLayout {
            visible: root.whole && root.single && root.info.type==="text"
            Layout.fillWidth: true
            Repeater {
                model: [["无衬线","sans"],["衬线","serif"],["等宽","mono"]]
                Action {
                    Layout.fillWidth:true
                    text:modelData[0]
                    selected:(root.info.font || "sans")===modelData[1]
                    onClicked: root.commit({font:modelData[1]})
                }
            }
            Action {
                text:"斜体"
                selected:!!root.info.italic
                onClicked:root.commit({italic:!selected})
            }
        }
        RowLayout {
            visible:root.whole && root.single && root.info.type==="text"
            Layout.fillWidth:true
            Label { text:"行距 (倍)" }
            Field {
                inputName:"lineHeight"
                value:Number(((root.info.lineHeight ?? 1)*1).toFixed(2))
                scrubMinimum:0.5
                scrubMaximum:10
                scrubStep:0.05
                onCommitted:v=>root.commit({lineHeight:v/1})
                onPreviewed:v=>root.adjust("object",{lineHeight:v/1})
            }
        }
        RowLayout {
            visible:root.whole && root.single && root.info.type==="text"
            Layout.fillWidth:true
            Repeater {
                model:[["左对齐","left"],["居中","center"],["右对齐","right"]]
                Action {
                    Layout.fillWidth:true
                    text:modelData[0]
                    selected:(root.info.textAlign || "left")===modelData[1]
                    onClicked:root.commit({textAlign:modelData[1]})
                }
            }
        }
        Rule {}
        RowLayout {
            visible: root.whole && root.single && root.info.type==="text"
            Layout.fillWidth: true
            Action {
                text:"粗体"
                selected:!!root.info.bold
                onClicked:root.commit({bold:!selected})
            }
            Label { text:"字距 (px)" }
            Field {
                value: root.info.spacing ?? 0
                scrubMinimum:0
                scrubMaximum:10000
                scrubStep:0.1
                onCommitted:v=>root.commit({spacing:v})
                onPreviewed:v=>root.adjust("object",{spacing:v})
            }
        }
        RowLayout {
            visible:root.whole
            Layout.fillWidth:true
            Label { text:"整体不透明度 (%)" }
            Field {
                inputName:"objectOpacity"
                value: root.info.mixedOpacity ? "多种" : Math.round((root.info.objectOpacity ?? 1)*100)
                scrubMinimum:0
                scrubMaximum:100
                onCommitted:v=>root.commit({objectOpacity:v/100})
                onPreviewed:v=>root.adjust("object",{objectOpacity:v/100})
            }
        }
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
            visible: root.hasNode && !!root.part.pairedHandles
            Layout.fillWidth: true
            Repeater {
                model: [["角点","corner"],["平滑","smooth"],["对称","symmetric"]]
                Action {
                    Layout.fillWidth: true
                    text: modelData[0]
                    symbol: modelData[1]
                    selected: (root.part.nodeMode || "corner") === modelData[1]
                    onClicked: root.backend.editPart({nodeMode:modelData[1]})
                }
            }
        }

        Label {
            visible: root.hasNode && !!root.part.pairedHandles
            text: root.part.nodeMode==="smooth" ? "两侧方向联动，长度分别调整" :
                  root.part.nodeMode==="symmetric" ? "两侧方向联动，长度相等" : "两侧控制柄独立调整"
        }
        Action {
            visible: !root.hasNode && !root.showStroke && (!root.whole || root.info.commonStroke!==false)
            Layout.fillWidth:true
            text: "＋ 添加描边"
            onClicked: {
                const change={pattern:"solid"}
                if (!(root.stroke?.width>0)) change.width=1.7
                if (root.stroke) root.strokeEdited(change)
                else root.backend.editObjectStroke(change)
            }
        }
        Label {
            visible: root.showStroke
            heading: true
            text: root.partStroke ? "描边 · 边 " + String(root.part.edge + 1).padStart(2,"0") :
                  root.mixed ? "描边 · 多种" : root.info.partialStroke ? "描边 · 部分边" : root.textObject ? "文字颜色" : "描边"
        }
        StrokeButtons {
            bodyOnly: root.partStroke ? !!root.part.closedContour : !!root.info.closedContour
            id: strokePresets
            objectName: "propertyStrokeSelector"
            visible: root.showStroke && !!root.stroke
            Layout.fillWidth: true
            Layout.preferredHeight: 34
            active: root.activeStrokePart
            onPicked: part => root.strokePresetRequested(part)
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 7
            visible: root.showStroke
            Swatch {
                id: strokeSwatch
                objectName: "propertyStrokeColor"
                swatchColor: root.differs("stroke") ? "transparent" : root.stroke?.stroke || root.info.strokeName || "#000000"
                label: root.textObject ? "文字颜色" : "描边颜色"
                onClicked: {
                    if (root.stroke) root.strokeColorRequested()
                    else root.chooseColor(strokeSwatch, "stroke")
                }
            }
            Field {
                numeric: false
                value: root.differs("stroke") ? "多种" : root.hexLabel(root.stroke?.stroke || root.info.strokeName)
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
                mixedValue: root.differs("opacity")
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
            visible: root.showStroke && !root.textObject
            Layout.fillWidth: true
            spacing: 9
            Label { text: "线宽（pt）" }
            Field {
                inputName: "objectStrokeWidthInput"
                scrubBaseline: (root.stroke?.width ?? 1.7)*.75
                value: root.differs("width") ? "多种" : Number((root.stroke?.width ?? root.info.width ?? 1.7)*0.75).toFixed(2)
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
            Action {
                visible: !!root.stroke
                text:"移除描边"
                onClicked: root.strokeEdited({pattern:"none"})
            }
        }

        RowLayout {
            visible:root.showStroke && !!root.stroke && root.whole && !!root.info.canFill
            Layout.fillWidth:true
            Label { text:"转角" }
            Repeater {
                model:[["尖角","miter"],["圆角","round"],["斜角","bevel"]]
                Action {
                    Layout.fillWidth:true
                    text:modelData[0]
                    selected:!root.differs("join") && (root.stroke?.join ?? (root.stroke?.cap==="round"?"round":"miter"))===modelData[1]
                    onClicked:root.strokeEdited({join:modelData[1]})
                }
            }
        }
        Rule { visible: root.whole && !!root.info.canFill }
        RowLayout {
            visible: root.whole && !!root.info.canFill
            Layout.fillWidth:true
            Label { heading:true; text:"填充" }
            Swatch {
                id: fillSwatch
                visible: !!root.info.hasFill || !!root.info.mixedFill
                swatchColor: root.info.hasFill && !root.info.mixedFill ? root.info.fillName : "transparent"
                label: "填充颜色"
                onClicked: root.chooseColor(fillSwatch, "fill")
            }
            Field {
                visible: fillSwatch.visible
                numeric:false
                value: root.info.mixedFill ? "多种" : root.hexLabel(root.info.fillName)
                onCommitted: v => {
                    if (/^#[0-9a-f]{6}$/i.test(v))
                        root.commit({fillColor:v})
                }
            }
            Action {
                Layout.fillWidth: !fillSwatch.visible
                text:fillSwatch.visible ? "移除填充" : "＋ 添加填充"
                onClicked:root.commit({fill:fillSwatch.visible ? "none" : Theme.artFill.toString()})
            }
        }
        RowLayout {
            visible:root.whole && !!root.info.canFill && !!root.info.allFilled
            Layout.fillWidth:true
            Label { text:"填充不透明度 (%)" }
            Field {
                inputName:"fillOpacity"
                scrubBaseline: (root.info.fillOpacity ?? 1)*100
                value:root.info.mixedFillOpacity ? "多种" : Number(((root.info.fillOpacity ?? 1)*100).toFixed(2))
                scrubMinimum:0
                scrubMaximum:100
                scrubStep:1
                onCommitted:v=>root.commit({fillOpacity:v/100})
                onPreviewed:v=>root.adjust("object",{fillOpacity:v/100})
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
                enabled: root.hasNode ? parent.edges.length>(parent.closed ? 3 : 1) : !!parent.edge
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
                visible: !root.hasNode
                text: "反向"
                onClicked: parent.edit("reverse")
            }
            Action {
                visible: root.hasNode && !!root.part.canBreak
                Layout.fillWidth:true
                text:"在此断开"
                onClicked:root.backend.command({op:"path.open",id:root.part.id,node:root.part.node})
            }
            Action {
                visible: root.hasNode && !parent.closed && parent.edges.length>1 &&
                         (root.part.node===parent.edges[0].from || root.part.node===parent.edges[parent.edges.length-1].to)
                Layout.fillWidth: true
                text: "闭合"
                onClicked: root.backend.command({op:"path.join",id:root.part.id,node:parent.edges[0].from,
                    otherId:root.part.id,otherNode:parent.edges[parent.edges.length-1].to})
            }
        }
        Action {
            visible: !root.whole
            Layout.fillWidth:true
            text:"返回整个图形"
            onClicked: root.wholeRequested()
        }

        RowLayout {
            visible:root.whole && !!root.info.canAlign
            Layout.fillWidth:true
            Label { heading:true; text:"对齐到" }
            Action { text:"选区"; selected:!root.useLast; onClicked:root.backend.alignLast=false }
            Action {
                visible: !!root.info.anchorId
                text:"最后选中项"
                selected:root.useLast
                onClicked:root.backend.alignLast=true
            }
        }
        GridLayout {
            visible:root.whole && !!root.info.canAlign
            Layout.fillWidth:true
            columns:3
            Repeater {
                model:[["靠左","left"],["水平居中","center"],["靠右","right"],
                       ["靠上","top"],["垂直居中","middle"],["靠下","bottom"]]
                Action {
                    Layout.fillWidth:true
                    text:modelData[0]
                    onClicked:root.backend.command({op:"align",axis:modelData[1]})
                }
            }
        }
        RowLayout {
            visible:root.whole && !!root.info.canDistribute
            Layout.fillWidth:true
            Action { Layout.fillWidth:true; text:"水平等间距"; onClicked:root.backend.command({op:"align",axis:"spaceX"}) }
            Action { Layout.fillWidth:true; text:"垂直等间距"; onClicked:root.backend.command({op:"align",axis:"spaceY"}) }
        }

        Label {
            visible: root.whole && root.info.count===2 && !!root.info.canAlign
            text:"选择至少 3 个图形可调整等间距"
            Layout.fillWidth:true
            wrapMode:Text.Wrap
        }
        Rule { visible: !!root.info.canBoolean }
        Label { visible: !!root.info.canBoolean; heading:true; text:"形状运算" }
        GridLayout {
            visible: !!root.info.canBoolean
            columns: root.narrow ? 3 : 5
            Layout.fillWidth:true
            Repeater {
                model:[["合并","union"],["减上层","subtract"],["交集","intersect"],["排除","xor"],["分割","divide"]]
                Action {
                    visible:index<4 || !!root.info.canDivide
                    Layout.fillWidth:true
                    text:modelData[0]
                    symbol:modelData[1]
                    objectName:"inspectorBoolean-"+symbol
                    tip:["保留两个图形覆盖的全部区域","用上层图形在底层挖孔","只保留重叠部分","去掉重叠部分","沿轮廓拆成独立区域"][index]
                    readonly property bool previewing: visible && enabled && (hovered || activeFocus)
                    onPreviewingChanged: root.operationPreview(previewing ? symbol : "")
                    onClicked:{
                        root.operationPreview("")
                        root.backend.command({op:"boolean",mode:symbol})
                    }
                }
            }
        }

        Rule { visible:root.multiple }
        Label { visible:root.whole; heading:true; text:"排列" }
        GridLayout {
            visible:root.whole
            columns:root.narrow ? 2 : 4
            Layout.fillWidth:true
            Action { Layout.fillWidth:true; text:"左右翻转"; onClicked:root.backend.command({op:"flip"}) }
            Action { Layout.fillWidth:true; text:"上下翻转"; onClicked:root.backend.command({op:"flip",axis:"vertical"}) }
            Action { Layout.fillWidth:true; text:"置顶"; onClicked:root.backend.command({op:"layer",mode:"front"}) }
            Action { Layout.fillWidth:true; text:"置底"; onClicked:root.backend.command({op:"layer",mode:"back"}) }
        }
        RowLayout {
            visible:root.whole
            Layout.fillWidth:true
            Action {
                visible:!!root.info.canGroup || !!root.info.canUngroup
                Layout.fillWidth:true
                text:root.info.canUngroup ? "取消编组" : "编组"
                onClicked:root.backend.command({op:root.info.canUngroup ? "ungroup" : "group"})
            }
            Action { Layout.fillWidth:true; text:"重复排列…"; onClicked:root.repeatRequested() }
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
        onColorPreviewed: (value,opacity,changes) => {
            const fields = {}
            if (targetField==="fill") {
                if (changes.stroke!==undefined) fields.fillColor=changes.stroke
                if (changes.opacity!==undefined) fields.fillOpacity=opacity
            } else fields[targetField] = Qt.rgba(value.r,value.g,value.b,opacity).toString()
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
        font.pixelSize: Math.round((heading ? 14 : 12)*Theme.textScale)
        font.weight: heading ? Font.DemiBold : Font.Normal
    }

    component Field: Rectangle {
        id: field
        Layout.fillWidth: true
        Layout.minimumWidth: 34
        implicitHeight: Math.ceil(29*Theme.textScale)
        radius: 7
        color: entry.activeFocus ? Theme.surface : Theme.sector
        border.width: 1
        border.color: entry.activeFocus ? Theme.accent : Theme.divider
        property var value
        property string inputName: ""
        property string inputLabel: ""
        property bool numeric: true
        property real scrubBaseline:0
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
            scrubValue: field.value==="多种" ? field.scrubBaseline : Number(field.value)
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
        property string symbol: ""
        readonly property bool hovered: hover.hovered
        readonly property bool inspectorAction:true
        property string tip: ""
        Accessible.description: tip
        Controls.ToolTip.text: tip
        Controls.ToolTip.visible: !!tip && (hovered || activeFocus) && visible
        Controls.ToolTip.delay: activeFocus ? 0 : 450
        border.color: activeFocus ? Theme.accent : "transparent"
        border.width: activeFocus ? 1 : 0
        onActiveFocusChanged: if (activeFocus) root.revealAction(action)
        Keys.onPressed:event=>{
            switch(event.key) {
            case Qt.Key_Return: case Qt.Key_Enter: case Qt.Key_Space:
                if (!event.isAutoRepeat) clicked()
                break
            case Qt.Key_Left: case Qt.Key_Up: case Qt.Key_Backtab: root.focusFirstAction(action,-1); break
            case Qt.Key_Right: case Qt.Key_Down: case Qt.Key_Tab: root.focusFirstAction(action,1); break
            case Qt.Key_Escape: case Qt.Key_F6: root.pickerHost.forceActiveFocus(); break
            default: return
            }
            event.accepted=true
        }
        signal clicked()
        implicitWidth: actionLabel.implicitWidth + 14
        implicitHeight: Math.ceil((symbol ? 54 : 29)*Theme.textScale)
        radius: 7
        opacity: enabled ? 1 : 0.48
        color: selected ? Theme.helpChipBg : hover.hovered ? Theme.sector : "transparent"
        Accessible.role: Accessible.Button
        Accessible.name: text
        Accessible.onPressAction: if (enabled) clicked()
        Column {
            anchors.centerIn:parent
            Loader {
                anchors.horizontalCenter:parent.horizontalCenter
                width:28; height:28
                active:!!action.symbol
                visible:active
                sourceComponent:OperationSymbol { mode:action.symbol }
            }
            Label { id: actionLabel; anchors.horizontalCenter:parent.horizontalCenter; text: action.text }
        }
        HoverHandler { id: hover; cursorShape: action.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor }
        TapHandler { onTapped: action.clicked() }
    }
}
