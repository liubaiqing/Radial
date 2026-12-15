import QtQuick
import QtQuick.Shapes
import "IconData.js" as IconLib

// Lucide 线性图标：24 视口、圆端点、圆连接、1.8 px 描边
Item {
    id: root
    property string name: ""
    property color color: Theme.ink
    property real weight: 1.8
    property real painted: 24

    implicitWidth: 24
    implicitHeight: 24
    opacity: name === "" ? 0 : 1

    Shape {
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        transform: Scale {
            xScale: root.width / root.painted
            yScale: root.height / root.painted
        }
        ShapePath {
            strokeColor: root.color
            strokeWidth: root.weight
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg { path: IconLib.IconData[root.name] !== undefined ? IconLib.IconData[root.name] : "" }
        }
    }
}
