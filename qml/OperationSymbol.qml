import QtQuick

Canvas {
    id: icon
    required property string mode
    property color ink: Theme.gestureIcon
    implicitWidth: 24
    implicitHeight: 24
    onModeChanged: requestPaint()
    onInkChanged: requestPaint()
    onPaint: {
        const c = getContext("2d")
        c.reset()
        c.scale(width/48,height/48)
        c.strokeStyle = ink
        c.fillStyle = ink
        c.lineWidth = 2.5
        c.lineCap = "round"
        function dot(x,y,r) {
            c.beginPath()
            c.arc(x,y,r,0,2*Math.PI)
            c.fill()
        }
        function shape(points) {
            c.beginPath()
            c.moveTo(points[0],points[1])
            for (let i=2;i<points.length;i+=2) c.lineTo(points[i],points[i+1])
            c.closePath()
            c.fill()
        }
        if (mode==="linear") {
            dot(7,24,6); dot(24,24,6); dot(41,24,6)
        } else if(mode==="radial") {
            dot(24,24,2); dot(24,8,6); dot(24,40,6); dot(8,24,6); dot(40,24,6)
        } else if(mode==="corner" || mode==="smooth" || mode==="symmetric") {
            const corner=mode==="corner"
            const y=corner?11:24
            c.beginPath()
            c.moveTo(3,37)
            if (corner) { c.lineTo(24,y); c.lineTo(45,37) }
            else {
                const x=mode==="smooth"?15:9
                const h=mode==="smooth"?18:14
                c.quadraticCurveTo(x,h,24,y)
                c.quadraticCurveTo(39,34,45,9)
                c.moveTo(x,h); c.lineTo(39,34)
                c.stroke()
                dot(x,h,3); dot(39,34,3)
            }
            if(corner) c.stroke()
            c.fillRect(20,y-4,8,8)
        } else if(mode==="divide") {
            shape([1,4,27,4,27,14,14,14,14,29,1,29])
            shape([34,19,47,19,47,44,21,44,21,34,34,34])
            c.fillRect(19,19,10,10)
        } else {
            c.globalAlpha = 0.35
            c.strokeRect(3,6,26,24)
            c.strokeRect(19,18,26,24)
            c.globalAlpha = 1
            if(mode==="union" || mode==="intersect") c.fillRect(19,18,10,12)
            if(mode!=="intersect") shape([3,6,29,6,29,18,19,18,19,30,3,30])
            if(mode==="union" || mode==="xor") shape([29,18,45,18,45,42,19,42,19,30,29,30])
        }
    }
}
