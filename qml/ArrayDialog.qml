import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as C

TraceDialog {
    id: dialog
    required property var backend
    required property var board
    objectName: "arrayDialog"
    title: "重复排列"
    anchors.centerIn: null
    property bool picking: false
    dim: picking
    closePolicy: picking ? C.Popup.CloseOnEscape : C.Popup.CloseOnEscape | C.Popup.CloseOnPressOutside
    C.Overlay.modal: MouseArea {
        enabled: dialog.picking
        cursorShape: Qt.CrossCursor
        onClicked: mouse=>{
            const point=mapToItem(dialog.board,mouse.x,mouse.y)
            const origin=dialog.board.viewOrigin
            cx.setNumber((point.x-origin.x)/dialog.board.viewScale)
            cy.setNumber((point.y-origin.y)/dialog.board.viewScale)
            dialog.picking=false
        }
    }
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
    confirmText: single ? "应用变换" : "生成 "+(total.value-1)+" 组副本"
    readonly property var fields: radial ? [degree,cx,cy] : [dx,dy]
    readonly property bool valid: fields.every(f=>f.valid) &&
        (radial ? Math.abs(degree.number%360)>1e-9 : dx.number!==0 || dy.number!==0)
    readonly property bool overlaps: {
        if (!radial || !valid || single) return false
        for (let i=1; i<total.value; ++i) {
            const turns=degree.number*i/360
            if (Math.abs(turns-Math.round(turns))<1e-8) return true
        }
        return false
    }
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
    onAboutToHide: { picking=false; board.previewArray({}) }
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
        function setNumber(value) { input.text=String(Number(value.toFixed(8))) }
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
                model: ["直线排列","环形排列"]
                Rectangle {
                    objectName: "arrayMode-"+index
                    readonly property bool picked: dialog.radial===(index===1)
                    Layout.fillWidth: true
                    implicitHeight: 44
                    radius: 17
                    color: picked ? Theme.inkToolbar : Theme.sector
                    Row {
                        anchors.centerIn: parent
                        spacing: 8
                        OperationSymbol { mode:index===0?"linear":"radial"; ink:parent.parent.picked?Theme.surface:Theme.ink }
                        Label { anchors.verticalCenter: parent.verticalCenter; text:modelData; color:parent.parent.picked ? Theme.surface : Theme.ink }
                    }
                    TapHandler { onTapped: { dialog.picking=false; dialog.radial=index===1 } }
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
            Label { visible:!dialog.radial; text:"每步水平 (px)" }
            Field { id:dx; objectName:"dx"; label:"水平位移"; visible:!dialog.radial; initial:"80" }
            Label { visible:!dialog.radial; text:"每步垂直 (px)" }
            Field { id:dy; objectName:"dy"; label:"垂直位移"; visible:!dialog.radial; initial:"0" }
            Label { visible:dialog.radial; text:"每步旋转 (°)" }
            Field { id:degree; objectName:"degrees"; label:"旋转角度"; visible:dialog.radial; initial:"90" }
            Label { visible:dialog.radial; text:"中心 X (px)" }
            Field { id:cx; objectName:"cx"; label:"中心 X"; visible:dialog.radial; initial:"0" }
            Label { visible:dialog.radial; text:"中心 Y (px)" }
            Field { id:cy; objectName:"cy"; label:"中心 Y"; visible:dialog.radial; initial:"0" }
        }
        RowLayout {
            visible: dialog.radial
            Repeater {
                model: ["均分整圈",dialog.picking?"请点击画布…":"在画布上选中心"]
                Rectangle {
                    objectName: index===0?"arrayEven":"arrayPickCenter"
                    Layout.fillWidth:true
                    implicitHeight:36
                    radius:10
                    color:Theme.sector
                    enabled:index===1 || !dialog.single
                    opacity:enabled?1:0.45
                    Label { anchors.centerIn:parent; text:modelData }
                    TapHandler { onTapped: {
                        if (index===0) degree.setNumber(360/total.value)
                        else dialog.picking=!dialog.picking
                    } }
                }
            }
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            color: dialog.valid && !dialog.overlaps ? Theme.inkMuted : Theme.danger
            text: !dialog.valid ? "请指定有效的位移或旋转角度" :
                dialog.overlaps ? "部分副本会重合，可点击均分整圈重新排布。" :
                (dialog.single ? "只变换原件" : "新增 "+(total.value-1)+" 组选区副本")+
                (dialog.radial ? " · 正角度逆时针，中心为画布坐标" : " · 正值向右、向下")
        }
    }
}
