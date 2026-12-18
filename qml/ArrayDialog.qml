import QtQuick
import QtQuick.Layouts

TraceDialog {
    id: dialog
    required property var backend
    required property var board
    objectName: "arrayDialog"
    title: "精确变换与阵列"
    anchors.centerIn: null
    dim: false
    property bool leftSide: false
    x: leftSide ? 20 : Math.max(20,parent.width-width-20)
    y: Math.max(12,(parent.height-height)/2)
    onAboutToShow: {
        const selected=backend.selectionInfo()
        const px=board.viewOrigin.x+board.viewScale*((selected.x || 0)+(selected.w || 0)/2)
        leftSide=px>parent.width/2
        board.previewArray(proposal)
    }
    cancellable: true
    property bool radial: false
    readonly property bool single: total.value===1
    confirmText: single ? "应用变换" : "创建阵列"
    readonly property var fields: radial ? [degree,cx,cy] : [dx,dy]
    readonly property bool valid: fields.every(f=>f.valid) &&
        (radial ? Math.abs(degree.number%360)>1e-9 : dx.number!==0 || dy.number!==0)
    readonly property var proposal: {
        const request={op:"array",mode:radial?"radial":"linear",count:total.value}
        if(radial) {
            request.degrees=degree.number
            request.cx=cx.number
            request.cy=cy.number
        } else {
            request.dx=dx.number
            request.dy=dy.number
        }
        return valid ? request : {}
    }
    onProposalChanged: if (visible && board) board.previewArray(proposal)
    onAboutToHide: board.previewArray({})
    onAccepted: {
        const response=valid ? backend.command(proposal) : {ok:false,error:"请指定有效的位移或旋转角度"}
        if(!response.ok) {
            backend.reportProjectMessage(response.error)
            Qt.callLater(()=>dialog.open())
        }
    }

    component Label: Text {
        color: Theme.ink
        font.family: Theme.sans
        font.pixelSize: Theme.labelSize
    }
    component Field: Rectangle {
        id: cell
        required property string initial
        required property string label
        readonly property real number: Number(input.text)
        readonly property bool valid: input.acceptableInput && Number.isFinite(number)
        Layout.fillWidth: true
        implicitHeight: Theme.controlHeight
        radius: 9
        color: Theme.sector
        border.color: !valid ? Theme.danger : input.activeFocus ? Theme.accent : Theme.divider
        NumericInput {
            id: input
            objectName: "array-"+cell.objectName
            Accessible.name: cell.label
            anchors.fill: parent
            anchors.leftMargin: 10
            anchors.rightMargin: 10
            verticalAlignment: TextInput.AlignVCenter
            font.family: Theme.mono
            font.pixelSize: Theme.labelSize
            color: Theme.ink
            selectByMouse: true
            text: cell.initial
            validator: DoubleValidator { locale:"C"; bottom:-1e9; top:1e9; notation:DoubleValidator.StandardNotation }
            onScrubbed: value=>text=String(value)
        }
    }
    contentItem: ColumnLayout {
        spacing: 12
        RowLayout {
            Repeater {
                model: ["线性","环形"]
                Rectangle {
                    objectName: "arrayMode-"+index
                    readonly property bool picked: dialog.radial===(index===1)
                    Layout.fillWidth: true
                    implicitHeight: 34
                    radius: 17
                    color: picked ? Theme.inkToolbar : Theme.sector
                    Label { anchors.centerIn: parent; text:modelData; color:parent.picked ? Theme.surface : Theme.ink }
                    TapHandler { onTapped: dialog.radial=index===1 }
                }
            }
        }
        RowLayout {
            Label { text: "总数（含原件）"; Layout.fillWidth:true }
            NumberField {
                id: total
                objectName: "arrayCount"
                fieldLabel: "总数"
                from:1; to:256; value:4
                onScrubValue: v=>value=v
            }
        }
        GridLayout {
            columns: 2
            columnSpacing: 14
            rowSpacing: 9
            Label { visible:!dialog.radial; text:"水平位移 (px)" }
            Field { id:dx; objectName:"dx"; label:"水平位移"; visible:!dialog.radial; initial:"80" }
            Label { visible:!dialog.radial; text:"垂直位移 (px)" }
            Field { id:dy; objectName:"dy"; label:"垂直位移"; visible:!dialog.radial; initial:"0" }
            Label { visible:dialog.radial; text:"旋转角度 (°)" }
            Field { id:degree; objectName:"degrees"; label:"旋转角度"; visible:dialog.radial; initial:"90" }
            Label { visible:dialog.radial; text:"中心 X (px)" }
            Field { id:cx; objectName:"cx"; label:"中心 X"; visible:dialog.radial; initial:"0" }
            Label { visible:dialog.radial; text:"中心 Y (px)" }
            Field { id:cy; objectName:"cy"; label:"中心 Y"; visible:dialog.radial; initial:"0" }
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            color: dialog.valid ? Theme.inkMuted : Theme.danger
            text: !dialog.valid ? "请指定有效的位移或旋转角度" :
                (dialog.single ? "只变换原件" : "新增 "+(total.value-1)+" 组选区副本")+
                (dialog.radial ? " · 正角度逆时针，中心为画布坐标" : " · 正值向右、向下")
        }
    }
}
