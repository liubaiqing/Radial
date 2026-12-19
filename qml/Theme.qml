pragma Singleton
import QtQuick

QtObject {
    property var overrides: ({})
    property string preference: "system"
    readonly property string effectiveTheme: ThemeCatalog.effective(preference,ThemeCatalog.systemDark)
    readonly property var colors: ThemeCatalog.roles(effectiveTheme)
    function resolve(role, fallback) { return overrides[role] ?? colors[role] ?? fallback }
    readonly property color originGuide: resolve("originGuide","#9989AB")
    readonly property color cursorAccent: resolve("cursorAccent",effectiveTheme==="iris" ? "#6945DD" : selectionOutline)
    readonly property color selectionOutline: resolve("selectionOutline","#6441D6")
    readonly property color selectionActive: resolve("selectionActive","#B8A4EF")
    readonly property color selectionHandle: resolve("selectionHandle","#E8E0FC")
    readonly property color controlAlternate: resolve("controlAlternate","#226BA5")
    readonly property color geometryCenter: resolve("geometryCenter","#D3262E")
    readonly property color pathPreview: resolve("pathPreview","#8A68CD")
    readonly property color invalidCut: resolve("invalidCut","#CE425D")
    readonly property color smartGuide: resolve("smartGuide","#A042BA")
    readonly property color guideBadge: resolve("guideBadge","#503482")
    readonly property color guideText: resolve("guideText","#FFFFFF")
    readonly property color shadowInk: resolve("shadowInk","#0F1430")
    readonly property color pressedInk: resolve("pressedInk","#1C1730")
    readonly property color ringLabel: resolve("ringLabel","#302641")
    readonly property color toolbarText: resolve("toolbarText","#302940")
    readonly property color ringTab: resolve("ringTab","#392A58")
    readonly property color searchInk: resolve("searchInk","#3D3554")
    readonly property color attributeInk: resolve("attributeInk","#493B61")
    readonly property color dockHover: resolve("dockHover","#4A3B5E")
    readonly property color ringNumber: resolve("ringNumber","#503A74")
    readonly property color labelSoft: resolve("labelSoft","#514A64")
    readonly property color exportInk: resolve("exportInk","#615770")
    readonly property color groupHover: resolve("groupHover","#6949BC")
    readonly property color groupInk: resolve("groupInk","#6A6080")
    readonly property color windowControlInk: colors.windowControlInk ?? exportMuted
    readonly property color exportMuted: resolve("exportMuted","#6B6478")
    readonly property color cropShade: resolve("cropShade","#73251D3A")
    readonly property color inputFocus: resolve("inputFocus","#7754AE")
    readonly property color secondaryMuted: resolve("secondaryMuted","#8E86A3")
    readonly property color dangerText: resolve("dangerText","#9C3953")
    readonly property color curveGuide: resolve("curveGuide","#9C87CB")
    readonly property color dangerStrong: resolve("dangerStrong","#A6334A")
    readonly property color ringGuide: resolve("ringGuide","#AD97E3")
    readonly property color warning: resolve("warning","#B44D72")
    readonly property color fillBorder: resolve("fillBorder","#C4BED2")
    readonly property color toolbarBadge: resolve("toolbarBadge","#CBB8F4")
    readonly property color inputOutline: resolve("inputOutline","#CBD4DF")
    readonly property color headerBorder: resolve("headerBorder","#DBD8E6")
    readonly property color menuBorder: resolve("menuBorder","#DCD8E7")
    readonly property color frameBorder: resolve("frameBorder","#DCD8E8")
    readonly property color attributeBorder: resolve("attributeBorder","#E0DCEA")
    readonly property color railBorder: resolve("railBorder","#E4E1EF")
    readonly property color exportSelected: resolve("exportSelected","#ECE6F6")
    readonly property color thinBorder: resolve("thinBorder","#ECE9F3")
    readonly property color buttonHover: resolve("buttonHover","#EEE9FA")
    readonly property color cancelHover: resolve("cancelHover","#EFECF5")
    readonly property color toastBackground: resolve("toastBackground","#F1EEF9")
    readonly property color dangerWash: resolve("dangerWash","#F3DDE1")
    readonly property color dockInk: resolve("dockInk","#F5F1FA")
    readonly property color dialogShade: resolve("dialogShade","#352A2246")
    readonly property color ringPreviewInk: resolve("ringPreviewInk","#3A4B67")
    readonly property color contrastInk: resolve("contrastInk","#FFFFFF")
    readonly property color cutHandle: resolve("cutHandle","#FFFFFF")
    readonly property color cropHandle: resolve("cropHandle","#FFFFFF")
    readonly property color toolBadgeText: resolve("toolBadgeText","#FFFFFF")
    readonly property var overlay: ({cutHandle:cutHandle,originGuide:originGuide,selectionOutline:selectionOutline,selectionActive:selectionActive,selectionHandle:selectionHandle,controlAlternate:controlAlternate,geometryCenter:geometryCenter,pathPreview:pathPreview,invalidCut:invalidCut,smartGuide:smartGuide,guideBadge:guideBadge,guideText:guideText})

    // ---- 工作区 ----
    readonly property color workspace: resolve("workspace","#EBE9F6")
    readonly property color dot: resolve("dot","#C3BED8")
    readonly property real dotSpacing: 24
    readonly property real dotSize: 1.4

    // ---- 面 ----
    readonly property color surface: resolve("surface","#FFFFFF")
    readonly property color board: "#FFFFFF"

    // ---- 文字 ----
    readonly property color ink: resolve("ink","#2A2246")
    readonly property color inkToolbar: resolve("inkToolbar","#312744")
    readonly property color inkSoft: resolve("inkSoft","#635D7E")
    readonly property color inkMuted: resolve("inkMuted","#68587F")
    readonly property color divider: resolve("divider","#DDDAEC")

    // ---- 强调 ----
    readonly property color accent: resolve("accent","#6441D6")
    readonly property color danger: resolve("danger","#B7374F")
    readonly property color dangerHover: resolve("dangerHover","#9C2940")
    readonly property color dangerTint: resolve("dangerTint","#FAE8ED")
    readonly property color gestureIcon: resolve("gestureIcon","#6A49C6")
    readonly property color toolSelected: resolve("toolSelected","#5B4C75")
    readonly property color helpChipBg: resolve("helpChipBg","#ECE6FC")
    readonly property color helpChipInk: resolve("helpChipInk","#51359B")

    readonly property real dialogRadius: 22
    readonly property real dialogPadding: 24
    readonly property real controlHeight: 32
    // Logical pixels already include monitor scaling. Only grow for larger UI fonts.
    readonly property FontMetrics uiMetrics: FontMetrics {}
    readonly property real textScale: Math.max(1,Math.min(1.4,uiMetrics.font.pixelSize/14))
    readonly property int labelSize: 14
    readonly property int captionSize: 12
    readonly property int headingSize: 22

    // ---- 环 ----
    readonly property color sector: resolve("sector","#F2EFF9")
    readonly property color sectorHot: resolve("sectorHot","#DCD0FF")
    readonly property color sectorDivider: resolve("sectorDivider","#FFFFFF")
    readonly property color ringCenter: resolve("ringCenter","#312744")
    readonly property color ringCenterSub: resolve("ringCenterSub","#E7DAFA")
    readonly property real ringDiameter: 360
    readonly property real ringViewBox: 330
    readonly property real ringOuter: 159
    readonly property real ringInner: 66
    readonly property real ringCore: 54
    readonly property real ringIconRadius: 113
    readonly property real ringDigitRadius: 73

    // ---- 图稿 ----
    readonly property color artInk: "#233454"
    readonly property color artFill: "#DDF4FA"
    readonly property var spectrum: ["#8250CE", "#2696E3", "#23BE8A", "#F4CC22", "#FF8F25", "#F24454"]

    // ---- 阴影 ----
    readonly property color shadowSoft: resolve("shadowSoft","#1F0F1430")
    readonly property color shadowBoard: resolve("shadowBoard","#260F1430")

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
