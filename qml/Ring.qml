import QtQuick
import QtQuick.Shapes

// 环形命令菜单
// 视口 330：外径 159、内径 57、环心 54、图标半径 113、编号半径 73（规范 §5）
// 固定八格；内容按 shift 连续滑动（转鼓），图形与文字始终正立。
Item {
    id: root

    property var entries: []          // [{label, icon, action, d, w, h}]
    property real shift: 0
    property int hot: -1              // 命中项在 entries 中的下标
    property string ringName: "操作环"
    property string centerHint: "松开取消"

    readonly property int slots: Math.min(8, Math.max(entries.length, 1))
    readonly property real step: 2 * Math.PI / slots
    readonly property int roundedShift: Math.round(shift)
    readonly property real drumDelta: shift - roundedShift

    implicitWidth: 330
    implicitHeight: 330

    function entryIndexForSlot(slot) {
        const count = entries.length;
        if (count === 0)
            return -1;
        return (((slot + roundedShift) % count) + count) % count;
    }

    function entryForSlot(slot) {
        const index = entryIndexForSlot(slot);
        return index < 0 ? null : entries[index];
    }

    function entryIndexForPoint(x, y) {
        const dx = x - 165;
        const dy = y - 165;
        const distance = Math.sqrt(dx * dx + dy * dy);
        if (distance < 54 || distance > 159)
            return -1;
        const slot = Math.round(Math.atan2(dy, dx) / step + roundedShift);
        const index = entryIndexForSlot(slot - roundedShift);
        return index;
    }

    function pointOfSlot(slot, radius) {
        const angle = (slot - drumDelta) * step;
        return Qt.point(165 + Math.sin(angle) * radius, 165 - Math.cos(angle) * radius);
    }

    function sectorPath(index) {
        const stepDeg = 360 / slots;
        const half = stepDeg / 2;
        const rad = Math.PI / 180;
        const at = function (deg, radius) {
            const a = (deg - 90) * rad;
            return (165 + Math.cos(a) * radius).toFixed(2) + " " + (165 + Math.sin(a) * radius).toFixed(2);
        };
        const a0 = index * stepDeg - half;
        const a1 = index * stepDeg + half;
        return "M" + at(a0, 159) + " A159 159 0 0 1 " + at(a1, 159) +
               " L" + at(a1, 57) + " A57 57 0 0 0 " + at(a0, 57) + " Z";
    }

    Repeater {
        model: root.slots
        delegate: Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "#FFFFFF"
                strokeWidth: 3
                fillColor: root.entryIndexForSlot(index) === root.hot ? "#DCD0FF" : "#F2EFF9"
                PathSvg { path: root.sectorPath(index) }
            }
        }
    }

    Repeater {
        model: root.slots
        delegate: Item {
            anchors.fill: parent
            readonly property var entry: root.entryForSlot(index)
            readonly property point iconPos: root.pointOfSlot(index, 113)
            readonly property point digitPos: root.pointOfSlot(index, 73)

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
                            strokeColor: "#3A4B67"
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
                color: "#503A74"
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
                color: "#302641"
            }
            Text {
                x: parent.digitPos.x - width / 2
                y: parent.digitPos.y - height / 2
                text: String(index + 1)
                font.family: Theme.mono
                font.pixelSize: 10
                color: "#726188"
            }
        }
    }

    Rectangle {
        width: 108
        height: 108
        radius: 54
        x: 165 - 54
        y: 165 - 54
        color: "#312744"
    }
    Text {
        x: 165 - 54
        y: 165 - 24
        width: 108
        horizontalAlignment: Text.AlignHCenter
        text: root.hot >= 0 && root.entries[root.hot] ? root.entries[root.hot].label : root.ringName
        font.family: Theme.sans
        font.pixelSize: 15
        font.weight: Font.Bold
        color: "#FFFFFF"
    }
    Text {
        x: 165 - 54
        y: 165 + 1
        width: 108
        horizontalAlignment: Text.AlignHCenter
        text: root.hot >= 0 ? "松 R 确认" : root.centerHint
        font.family: Theme.sans
        font.pixelSize: 11
        color: "#E7DAFA"
    }
}
