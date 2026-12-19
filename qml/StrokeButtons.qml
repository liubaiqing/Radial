import QtQuick
import QtQuick.Controls as C

Rectangle {
    id: root
    property bool bodyOnly: false
    property int active: -1
    signal picked(int part)
    height: 38
    color: Theme.sector
    radius: 10
    Row {
        anchors.fill: parent
        anchors.margins: 3
        spacing: 3
        Repeater {
            model: ["线头","线体","线尾"]
            Rectangle {
                visible: !root.bodyOnly || index===1
                width: root.bodyOnly ? root.width-6 : (root.width-12)/3
                height: root.height-6
                radius: 7
                color: root.active===index ? Theme.sectorHot : hover.hovered ? Theme.helpChipBg : "transparent"
                Accessible.name: modelData
                Accessible.role: Accessible.Button
                HoverHandler { id:hover;cursorShape:Qt.PointingHandCursor }
                C.ToolTip.visible: hover.hovered
                C.ToolTip.text: modelData
                C.ToolTip.delay: 450
                Canvas {
                readonly property color sampleInk: Theme.ink
                onSampleInkChanged: requestPaint()
                    anchors.centerIn: parent
                    width: 30; height: 16
                    onPaint: {
                        const ctx=getContext("2d")
                        ctx.reset()
                        ctx.translate(width/2,height/2)
                        if (index===0)ctx.scale(-1,1)
                        ctx.strokeStyle=sampleInk
                        ctx.fillStyle=sampleInk
                        ctx.lineWidth=2.3
                        ctx.lineCap="round"
                        ctx.beginPath();ctx.moveTo(-10,0);ctx.lineTo(9,0);ctx.stroke()
                        if(index!==1){
                            ctx.beginPath();ctx.moveTo(12,0);ctx.lineTo(4,-4);ctx.lineTo(4,4);ctx.closePath();ctx.fill()
                        }
                    }
                }
                TapHandler { onTapped: root.picked(index) }
            }
        }
    }
}
