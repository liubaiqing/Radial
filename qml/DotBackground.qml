import QtQuick

// 工作区淡紫点阵：间距 24 px，点径约 1.4 px
Item {
    id: root
    property bool gridVisible: true

    Canvas {
        id: canvas
        anchors.fill: parent
        renderStrategy: Canvas.Cooperative
        onPaint: {
            const ctx = getContext("2d");
            ctx.reset();
            if (!root.gridVisible)
                return;
            ctx.fillStyle = Theme.dot;
            const step = Theme.dotSpacing;
            const radius = Theme.dotSize / 2 + 0.15;
            for (let y = step / 2; y < height; y += step) {
                for (let x = step / 2; x < width; x += step) {
                    ctx.beginPath();
                    ctx.arc(x, y, radius, 0, Math.PI * 2);
                    ctx.fill();
                }
            }
        }
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        Connections {
            target: root
            function onGridVisibleChanged() { canvas.requestPaint(); }
        }
    }
}
