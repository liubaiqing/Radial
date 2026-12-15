import QtQuick
import QtQuick.Shapes

MouseArea {
    id: crop
    objectName: "exportCropPreview"
    required property var board
    signal confirmed(rect bounds)
    anchors.fill: parent
    hoverEnabled: true
    acceptedButtons: Qt.AllButtons
    preventStealing: true
    property rect bounds: Qt.rect(0,0,0,0)
    readonly property bool ready: bounds.width > 0 && bounds.height > 0
    readonly property rect frame: Qt.rect(board.viewOrigin.x + bounds.x * board.viewScale,
                                          board.viewOrigin.y + bounds.y * board.viewScale,
                                          bounds.width * board.viewScale, bounds.height * board.viewScale)
    property rect initial
    property point start
    property string action: ""
    readonly property string hoverAction: action || hit(mouseX,mouseY)
    cursorShape: {
        switch (hoverAction) {
        case "lt": case "rb": return Qt.SizeFDiagCursor
        case "rt": case "lb": return Qt.SizeBDiagCursor
        case "l": case "r": return Qt.SizeHorCursor
        case "t": case "b": return Qt.SizeVerCursor
        case "move": return Qt.SizeAllCursor
        default: return Qt.CrossCursor
        }
    }
    function hit(x,y) {
        if (!ready) return "draw"
        const dx=x-frame.x, dy=y-frame.y
        if (dx < -8 || dx > frame.width+8 || dy < -8 || dy > frame.height+8) return "draw"
        const sx=Math.min(8,frame.width/3), sy=Math.min(8,frame.height/3)
        const horizontal=dx<=sx ? "l" : dx>=frame.width-sx ? "r" : ""
        const vertical=dy<=sy ? "t" : dy>=frame.height-sy ? "b" : ""
        return (horizontal+vertical) || "move"
    }
    function adjust(x,y) {
        const dx=(x-start.x)/board.viewScale, dy=(y-start.y)/board.viewScale
        let l=initial.x, t=initial.y, r=l+initial.width, b=t+initial.height
        if (action==="draw") {
            const a=board.toScene(start)
            l=a.x; t=a.y; r=l+dx; b=t+dy
        } else if (action==="move") {
            bounds=Qt.rect(l+dx,t+dy,initial.width,initial.height)
            return
        } else {
            const min=1/board.viewScale
            if (action.includes("l")) l=Math.min(r-min,l+dx)
            if (action.includes("r")) r=Math.max(l+min,r+dx)
            if (action.includes("t")) t=Math.min(b-min,t+dy)
            if (action.includes("b")) b=Math.max(t+min,b+dy)
        }
        bounds=Qt.rect(Math.min(l,r),Math.min(t,b),Math.abs(r-l),Math.abs(b-t))
    }
    function confirm() {
        if (ready && !pressed) confirmed(bounds)
    }
    onVisibleChanged: {
        action=""
        bounds=Qt.rect(0,0,0,0)
    }
    onPressed: mouse => {
        if (mouse.button!==Qt.LeftButton) return
        initial=bounds
        start=Qt.point(mouse.x,mouse.y)
        action=hit(mouse.x,mouse.y)
    }
    onPositionChanged: mouse => { if (action) adjust(mouse.x,mouse.y) }
    onReleased: mouse => {
        if (!action || mouse.button!==Qt.LeftButton) return
        adjust(mouse.x,mouse.y)
        if (!ready) bounds=initial
        action=""
    }
    onCanceled: {
        if (action) bounds=initial
        action=""
    }
    onDoubleClicked: mouse => {
        if (mouse.button===Qt.LeftButton && hit(mouse.x,mouse.y)==="move") {
            action=""
            confirmed(bounds)
        } else mouse.accepted=false
    }
    onWheel: wheel => wheel.accepted=true

    Item {
        visible: crop.ready
        anchors.fill: parent
        readonly property color shade: Theme.cropShade
        Rectangle { color: parent.shade; width: parent.width; height: Math.max(0,crop.frame.y) }
        Rectangle { color: parent.shade; width: parent.width; y: crop.frame.y+crop.frame.height; height: Math.max(0,parent.height-y) }
        Rectangle { color: parent.shade; y: crop.frame.y; width: Math.max(0,crop.frame.x); height: crop.frame.height }
        Rectangle { color: parent.shade; y: crop.frame.y; x: crop.frame.x+crop.frame.width; width: Math.max(0,parent.width-x); height: crop.frame.height }
        Item {
            x: crop.frame.x; y: crop.frame.y
            width: crop.frame.width; height: crop.frame.height
            Rectangle { anchors.fill: parent; color: "transparent"; border.color: Theme.cropHandle }
            Shape {
                id: outline
                anchors.fill: parent
                ShapePath {
                    strokeWidth: 1.5
                    strokeColor: Theme.accent
                    fillColor: "transparent"
                    strokeStyle: ShapePath.DashLine
                    dashPattern: [4,3]
                    startX: 0; startY: 0
                    PathLine { x: outline.width; y: 0 }
                    PathLine { x: outline.width; y: outline.height }
                    PathLine { x: 0; y: outline.height }
                    PathLine { x: 0; y: 0 }
                }
            }
            Repeater {
                model: [[0,0],[0.5,0],[1,0],[1,0.5],[1,1],[0.5,1],[0,1],[0,0.5]]
                Rectangle {
                    required property var modelData
                    x: parent.width*modelData[0]-width/2
                    y: parent.height*modelData[1]-height/2
                    width: 9; height: 9; radius: 2
                    color: Theme.cropHandle
                    border.color: Theme.accent
                }
            }
        }
    }
    Card {
        anchors.right: parent.right; anchors.rightMargin: 32
        anchors.bottom: parent.bottom; anchors.bottomMargin: 47
        enabled: false; radius: 18; stroke: Theme.divider
        width: info.implicitWidth+32; height: info.implicitHeight+22
        Column {
            id: info
            anchors.centerIn: parent
            spacing: 5
            Text {
                font.family: Theme.sans; font.pixelSize: 13; font.weight: Font.DemiBold
                color: Theme.ink
                text: crop.ready ? "导出范围    "+Number(crop.bounds.width.toFixed(2))+" × "+Number(crop.bounds.height.toFixed(2))+" px" : "框选导出范围"
            }
            Text {
                font.family: Theme.sans; font.pixelSize: 13
                color: Theme.inkSoft
                lineHeight: 1.3
                text: crop.ready ? "拖边调整 · 框内移动 · 框外重画\nEnter 或双击框内导出 · Esc 退出" : "拖动鼠标画框 · Esc 退出"
            }
        }
    }
}
