import QtQuick
import QtQuick.Shapes

// 环形命令菜单
// 视口 330，扇区在主题环带内向两侧留出空隙。
// 固定八格；内容按 shift 连续滑动（转鼓），图形与文字始终正立。
Item {
    id: root

    property var entries: []          // [{label, icon, action, d, w, h}]
    property real shift: 0
    property int hot: -1              // 命中项在 entries 中的下标
    property string ringName: "操作环"
    property bool pinned: false
    property bool commandsEnabled: true
    property string actionHint: ""
    property string centerHint: "松开取消"

    readonly property int slots: Math.min(8, Math.max(entries.length, 1))
    readonly property real step: 2 * Math.PI / slots
    readonly property int roundedShift: Math.round(shift)
    property bool scrollable: false
    readonly property real lapPosition: scrollable ? wrap(shift, entries.length) : 0
    readonly property real lapProgress: scrollable ? lapPosition / entries.length : 0
    readonly property real progressRadius: 42
    readonly property real sectorAngleInset: 0.025
    readonly property real sectorInnerRadius: Theme.ringInner + 3
    readonly property real sectorOuterRadius: Theme.ringOuter - 3

    function numberLabel(index) {
        return String(index + 1).padStart(2, "0");
    }

    function progressPath(progress) {
        if (progress <= 0) return "";
        const start = pointAt(0, progressRadius);
        // A positive shift moves the sectors counterclockwise.
        const end = pointAt(-2 * Math.PI * progress, progressRadius);
        const large = progress > 0.5 ? 1 : 0;
        return "M" + start.x + " " + start.y + " A" + progressRadius + " " + progressRadius
               + " 0 " + large + " 0 " + end.x + " " + end.y;
    }
    readonly property int gateSlot: 5
    readonly property real gateAngle: (gateSlot - 0.5) * step
    readonly property real fraction: shift - Math.floor(shift)
    readonly property int visiblePieces: scrollable && fraction > 0 ? slots + 1 : slots

    function wrap(value, count) {
        return ((value % count) + count) % count;
    }

    function pieceEntry(index) {
        if (!scrollable) return entryIndexForSlot(index);
        const order = wrap(index + Math.floor(shift), entries.length);
        // Keep the original first eight in their numbered positions at rest.
        return order < slots ? (order + gateSlot) % slots : order;
    }

    function pieceAngle(index) {
        return scrollable ? gateAngle + (index + 0.5 - fraction) * step : index * step;
    }

    function pointAt(angle, radius) {
        return Qt.point(165 + Math.sin(angle) * radius, 165 - Math.cos(angle) * radius);
    }

    function pieceOpacity(index) {
        if (!scrollable) return 1;
        const center = index + 0.5 - fraction;
        return Math.max(0, Math.min(1, 2 * center, 2 * (slots - center)));
    }

    implicitWidth: 330
    implicitHeight: 330

    function entryIndexForSlot(slot) {
        const count = entries.length;
        if (count === 0)
            return -1;
        return (((slot + roundedShift) % count) + count) % count;
    }

    function sectorAngles(index) {
        const center = pieceAngle(index);
        const start = scrollable ? Math.max(gateAngle, center - step / 2) : center - step / 2;
        const end = scrollable ? Math.min(gateAngle + 2 * Math.PI, center + step / 2) : center + step / 2;
        return [start + sectorAngleInset, end - sectorAngleInset];
    }

    function entryIndexForPoint(x, y) {
        const dx = x - 165;
        const dy = y - 165;
        const distance = Math.hypot(dx, dy);
        if (distance < sectorInnerRadius || distance > sectorOuterRadius) return -1;

        const angle = Math.atan2(dx, -dy);
        const base = scrollable ? gateAngle : -step / 2;
        const offset = wrap(angle - base, 2 * Math.PI);
        const index = Math.floor(offset / step + (scrollable ? fraction : 0));
        const [start, end] = sectorAngles(index);
        const normalized = base + offset;
        const entryIndex = pieceEntry(index);
        return entries[entryIndex] && normalized >= start && normalized <= end ? entryIndex : -1;
    }

    function sectorPath(index) {
        const [start, end] = sectorAngles(index);
        return roundedSector(start,end,sectorInnerRadius,sectorOuterRadius);
    }

    function roundedSector(start,end,inner,outer) {
        if (end <= start) return "";
        const at = (angle, radius) => {
            const p = pointAt(angle, radius);
            return p.x.toFixed(2) + " " + p.y.toFixed(2);
        };
        const corner = Math.min(0.043,(end-start)/3);
        return "M" + at(start+corner,outer) + " A"+outer+" "+outer+" 0 0 1 " + at(end-corner,outer) +
               " Q"+at(end,outer)+" "+at(end,outer-7)+" L"+at(end,inner+7)+" Q"+at(end,inner)+" "+at(end-corner,inner)+
               " A"+inner+" "+inner+" 0 0 0 "+at(start+corner,inner)+" Q"+at(start,inner)+" "+at(start,inner+7)+
               " L"+at(start,outer-7)+" Q"+at(start,outer)+" "+at(start+corner,outer)+" Z";
    }

    Repeater {
        model: root.visiblePieces
        delegate: Shape {
            id: wedge
            width: parent.width
            height: parent.height
            readonly property bool selected: root.pieceEntry(index) === root.hot
            x: selected ? 4*Math.sin(root.pieceAngle(index)) : 0
            y: selected ? -4*Math.cos(root.pieceAngle(index)) : 0
            Behavior on x { NumberAnimation { duration: 80 } }
            Behavior on y { NumberAnimation { duration: 80 } }
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: Theme.ringGuide
                strokeWidth: wedge.selected ? 3 : -1
                fillColor: root.pieceEntry(index) === root.hot ? Theme.sectorHot : Theme.sector
                PathSvg { path: root.sectorPath(index) }
            }
        }
    }

    Repeater {
        model: root.visiblePieces
        delegate: Item {
            width: parent.width
            height: parent.height
            x: root.pieceEntry(index) === root.hot ? 4*Math.sin(root.pieceAngle(index)) : 0
            y: root.pieceEntry(index) === root.hot ? -4*Math.cos(root.pieceAngle(index)) : 0
            Behavior on x { NumberAnimation { duration: 80 } }
            Behavior on y { NumberAnimation { duration: 80 } }
            readonly property var entry: root.entries[root.pieceEntry(index)] || null
            readonly property point iconPos: root.pointAt(root.pieceAngle(index), Theme.ringIconRadius)
            readonly property point digitPos: root.pointAt(root.pieceAngle(index), Theme.ringDigitRadius)

            opacity: root.pieceOpacity(index) * (entry?.reason ? 0.4 : 1)

            // 元件实体预览：母版路径（60 单位）按 26 px 长边缩放
            Item {
                id: preview
                readonly property var item: parent.entry
                readonly property real masterW: item ? (item.w || 60) : 60
                readonly property real masterH: item ? (item.h || 55) : 55
                readonly property real unit: 26 / Math.max(masterW, masterH)

                visible: item !== null && item.d !== undefined && item.d !== ""
                width: masterW * unit
                height: masterH * unit
                x: parent.iconPos.x - width / 2
                y: parent.iconPos.y - height / 2 - 6

                Item {
                    width: preview.masterW
                    height: preview.masterH
                    scale: preview.unit
                    transformOrigin: Item.TopLeft

                    Shape {
                        anchors.fill: parent
                        preferredRendererType: Shape.CurveRenderer
                        ShapePath {
                            strokeColor: Theme.ringPreviewInk
                            strokeWidth: 1.35 / preview.unit
                            fillColor: "transparent"
                            capStyle: ShapePath.RoundCap
                            joinStyle: ShapePath.RoundJoin
                            PathSvg { path: (preview.item && preview.item.d !== undefined) ? String(preview.item.d) : "" }
                        }
                    }
                }
            }

            // 命令图标（操作环与对象环）
            Icon {
                visible: parent.entry !== null && (parent.entry.d === undefined || parent.entry.d === "")
                width: 22
                height: 22
                x: parent.iconPos.x - 11
                y: parent.iconPos.y - 21
                name: parent.entry ? parent.entry.icon : ""
                color: Theme.ringNumber
                weight: 1.7
            }

            Text {
                x: parent.iconPos.x - width / 2
                y: parent.iconPos.y + 4
                width: 76
                horizontalAlignment: Text.AlignHCenter
                text: parent.entry ? parent.entry.label : ""
                font.family: Theme.sans
                font.pixelSize: 12
                font.weight: Font.DemiBold
                color: Theme.ringLabel
            }
            Rectangle {
                visible: parent.entry !== null
                width: Math.max(23, entryNumber.implicitWidth + 8)
                height: 16
                radius: height / 2
                x: parent.digitPos.x - width / 2
                y: parent.digitPos.y - height / 2
                color: Theme.surface
                border.color: Theme.divider
                Text {
                    id: entryNumber
                    anchors.centerIn: parent
                    text: root.numberLabel(root.pieceEntry(index))
                    font.family: Theme.mono
                    font.pixelSize: 10
                    color: Theme.helpChipInk
                }
            }

        }
    }

    // The slot is wide at the rim and tapers toward the center.
    Item {
        visible: root.scrollable
        readonly property point start: root.pointAt(root.gateAngle, 89)
        x: start.x
        y: start.y
        width: 66
        height: 1
        transformOrigin: Item.Left
        rotation: root.gateAngle * 180 / Math.PI - 90
        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: Theme.surface
                strokeWidth: 2
                fillColor: Theme.helpChipBg
                PathSvg { path: "M 0 0 C 20 -0.5 32 -3 49 -10 C 59 -14 66 -11 66 -3 L 66 3 C 66 11 59 14 49 10 C 32 3 20 0.5 0 0 Z" }
            }
        }
    }
    Rectangle {
        visible: root.scrollable
        readonly property point tip: root.pointAt(root.gateAngle, 145)
        width: 24
        height: 24
        radius: 12
        x: tip.x - width / 2
        y: tip.y - height / 2
        color: Theme.inkToolbar
        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                fillColor: "transparent"
                strokeColor: Theme.surface
                strokeWidth: 1.25
                capStyle: ShapePath.RoundCap
                PathSvg { path: "M 8 10 A 4 4 0 0 1 16 10 L 16 15 A 4 4 0 0 1 8 15 Z M 12 8.5 L 12 11" }
            }
        }
    }
    Rectangle {
        width: 94
        height: 94
        radius: 47
        x: 165 - 47
        y: 165 - 47
        color: Theme.inkToolbar
    }
    Shape {
        visible: root.scrollable
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: Theme.toolSelected
            strokeWidth: 2.5
            fillColor: "transparent"
            PathAngleArc { centerX: 165; centerY: 165; radiusX: root.progressRadius; radiusY: root.progressRadius; startAngle: -90; sweepAngle: 360; moveToStart: true }
        }
        ShapePath {
            strokeColor: Theme.sectorHot
            strokeWidth: 2.5
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            PathSvg { path: root.progressPath(root.lapProgress) }
        }
    }
    Text {
        visible: root.scrollable
        x: 115
        y: 183
        width: 100
        horizontalAlignment: Text.AlignHCenter
        text: root.numberLabel(Math.floor(root.lapPosition)) + " / " + root.entries.length
        font.family: Theme.mono
        font.pixelSize: 9
        color: Theme.ringCenterSub
    }
    Text {
        x: 165 - 54
        y: root.scrollable ? 138 : 165 - 24
        width: 108
        horizontalAlignment: Text.AlignHCenter
        text: root.hot >= 0 && root.entries[root.hot] ? root.entries[root.hot].label : root.ringName
        font.family: Theme.sans
        font.pixelSize: 13
        font.weight: Font.Bold
        color: Theme.contrastInk
    }
    Text {
        x: 165 - 54
        y: root.scrollable ? 164 : 165 + 1
        width: 108
        horizontalAlignment: Text.AlignHCenter
        text: root.actionHint || root.entries[root.hot]?.reason || (root.hot >= 0 ? (!root.commandsEnabled ? "请先选择图形" : root.pinned ? "点击执行" : "松 R 确认")
                            : root.pinned ? root.centerHint : root.scrollable ? "滚轮浏览" : root.centerHint)
        font.family: Theme.sans
        font.pixelSize: 11
        color: Theme.ringCenterSub
    }
}
