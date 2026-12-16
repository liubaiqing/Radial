import QtQuick
import QtQuick.Shapes

// Theme-aware silhouette from radial.svg, in the original 128-unit viewport.
Item {
    id: mark
    required property color color
    Item {
        width: 128
        height: 128
        scale: mark.width / 128
        transformOrigin: Item.TopLeft
        Repeater {
            model: 3
            Shape {
                required property int index
                width: 128
                height: 128
                rotation: 6 + 120 * index
                opacity: 1 - index * 0.12
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: "transparent"
                    fillColor: mark.color
                    PathSvg { path: "M20 90C2 54 29 10 68 10C90 10 109 25 113 45C83 17 46 33 44 64L45 94Z" }
                }
            }
        }
        Rectangle { anchors.centerIn: parent; width: 14; height: 14; radius: 7; color: mark.color }
    }
}
