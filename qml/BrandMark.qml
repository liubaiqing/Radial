import QtQuick
import QtQuick.Shapes

// Theme-aware gradients from radial.svg, in the original 128-unit viewport.
Item {
    id: mark
    required property color color
    // Three local gradients per theme. Keep highlights tinted on white surfaces.
    readonly property var ramps: ({
        iris:   ["#E3D8FF","#C4ADFF","#825BEE", "#DDCBFF","#A583FF","#5630BA", "#B69CFF","#8555FA","#5233D7"],
        dusk:   ["#FFFFFF","#E8D8FF","#6334CE", "#FFFFFF","#AB83FF","#6334CE", "#AB83FF","#9562FF","#6334CE"],
        aurora: ["#FFFFFF","#54E8EA","#7553EF", "#FFFFFF","#54E8EA","#7553EF", "#54E8EA","#7553EF","#7553EF"],
        lagoon: ["#B4F3E6","#49E3B6","#008790", "#93EADA","#49E3B6","#008790", "#49E3B6","#008790","#008790"],
        ember:  ["#FFFFFF","#FFB73E","#E53A3B", "#FFFFFF","#FFB73E","#E53A3B", "#FFB73E","#E53A3B","#E53A3B"],
        peony:  ["#FFD1E0","#FF7297","#B82376", "#FFBED2","#FF7297","#B82376", "#FF7297","#B82376","#B82376"],
        cobalt: ["#FFFFFF","#50BCFF","#2644EE", "#FFFFFF","#50BCFF","#2644EE", "#50BCFF","#2644EE","#2644EE"],
        paper:  ["#D6D6D6","#AFAFAF","#414141", "#CCCCCC","#888888","#333333", "#999999","#555555","#181818"],
        ink:    ["#FFFFFF","#F2F2F2","#797979", "#FFFFFF","#E5E5E5","#797979", "#E5E5E5","#A6A6A6","#797979"]
    })
    readonly property var stops: ramps[Theme.effectiveTheme] || ramps.iris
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
                id: blade
                readonly property int offset: 3 * index
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: LinearGradient {
                        // SVG objectBoundingBox direction (0.25, 1) in blade coordinates.
                        x1: 13; y1: 10; x2: 31; y2: 96
                        GradientStop { position: 0; color: mark.stops[blade.offset] }
                        GradientStop { position: 0.5; color: mark.stops[blade.offset + 1] }
                        GradientStop { position: 1; color: mark.stops[blade.offset + 2] }
                    }
                    PathSvg { path: "M20 90C2 54 29 10 68 10C90 10 109 25 113 45C83 17 46 33 44 64L45 94Z" }
                }
            }
        }
        Rectangle { anchors.centerIn: parent; width: 14; height: 14; radius: 7; color: mark.color }
    }
}
