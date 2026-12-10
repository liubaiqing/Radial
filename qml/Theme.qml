pragma Singleton
import QtQuick

QtObject {
    // ---- 工作区 ----
    readonly property color workspace: "#EBE9F6"
    readonly property color dot: "#C3BED8"
    readonly property real dotSpacing: 24
    readonly property real dotSize: 1.4

    // ---- 面 ----
    readonly property color surface: "#FFFFFF"
    readonly property color board: "#FFFFFF"

    // ---- 文字 ----
    readonly property color ink: "#2A2246"
    readonly property color inkToolbar: "#312744"
    readonly property color inkSoft: "#635D7E"
    readonly property color inkMuted: "#68587F"
    readonly property color divider: "#DDDAEC"

    // ---- 强调 ----
    readonly property color accent: "#6441D6"
    readonly property color danger: "#B7374F"
    readonly property color dangerHover: "#9C2940"
    readonly property color dangerTint: "#FAE8ED"
    readonly property color gestureIcon: "#6A49C6"
    readonly property color toolSelected: "#5B4C75"
    readonly property color helpChipBg: "#ECE6FC"
    readonly property color helpChipInk: "#51359B"

    readonly property real dialogRadius: 22
    readonly property real dialogPadding: 24
    readonly property real controlHeight: 32
    readonly property int labelSize: 14
    readonly property int captionSize: 12
    readonly property int headingSize: 22

    // ---- 环 ----
    readonly property color sector: "#F2EFF9"
    readonly property color sectorHot: "#DCD0FF"
    readonly property color sectorDivider: "#FFFFFF"
    readonly property color ringCenter: "#312744"
    readonly property color ringCenterSub: "#E7DAFA"
    readonly property real ringDiameter: 360
    readonly property real ringViewBox: 330
    readonly property real ringOuter: 159
    readonly property real ringInner: 66
    readonly property real ringCore: 54
    readonly property real ringIconRadius: 113
    readonly property real ringDigitRadius: 73
    readonly property int holdMs: 240
    readonly property int holdMsMin: 160
    readonly property int holdMsMax: 600
    readonly property int tapWindowMs: 320

    // ---- 图稿 ----
    readonly property color artInk: "#233454"
    readonly property color artFill: "#DDF4FA"
    readonly property var spectrum: ["#8250CE", "#2696E3", "#23BE8A", "#F4CC22", "#FF8F25", "#F24454"]

    // ---- 阴影 ----
    readonly property color shadowSoft: "#1F0F1430"
    readonly property color shadowBoard: "#260F1430"

    // ---- 字体（按实际可用族回退：随包 OFL → 系统字体）----
    readonly property var availableFamilies: Qt.fontFamilies()
    function pick(candidates) {
        for (let i = 0; i < candidates.length; ++i)
            if (availableFamilies.indexOf(candidates[i]) >= 0)
                return candidates[i];
        return candidates[candidates.length - 1];
    }
    readonly property string sans: pick(["Noto Sans SC", "Microsoft YaHei UI", "Microsoft YaHei", "SimHei"])
    readonly property string mono: pick(["IBM Plex Mono", "Consolas", "Courier New"])
    readonly property string serif: pick(["Instrument Serif", "Georgia", "Times New Roman"])
    readonly property string dm: pick(["DM Sans", "Segoe UI", "Arial"])

    // ---- 尺寸 ----
    readonly property real pillHeight: 54
    readonly property real dockHeight: 72
    readonly property real dockIcon: 24
    readonly property real dockGap: 64
    readonly property real boardWidth: 900
    readonly property real boardHeight: 520
    readonly property real handleSize: 8
    readonly property real screenMargin: 22
}
