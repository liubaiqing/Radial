pragma Singleton
import QtQuick

QtObject {
    readonly property var entries: Object.freeze([
        Object.freeze({"key": "iris", "label": "鸢尾", "dark": false, "workspace": "#EBE9F6", "surface": "#FFFFFF", "accent": "#6441D6", "ink": "#2A2246"}),
        Object.freeze({"key": "dusk", "label": "暮紫", "dark": true, "workspace": "#171125", "surface": "#2D2242", "accent": "#C1A1FF", "ink": "#F4EEFF"}),
        Object.freeze({"key": "lagoon", "label": "松石", "dark": false, "workspace": "#E5F2EE", "surface": "#FFFFFF", "accent": "#007E75", "ink": "#103E40"}),
        Object.freeze({"key": "peony", "label": "蔷薇", "dark": false, "workspace": "#F9EAF0", "surface": "#FFFFFF", "accent": "#B6275B", "ink": "#481C33"}),
        Object.freeze({"key": "paper", "label": "白纸", "dark": false, "workspace": "#EDEDED", "surface": "#FFFFFF", "accent": "#161616", "ink": "#161616"}),
        Object.freeze({"key": "aurora", "label": "极夜", "dark": true, "workspace": "#101429", "surface": "#202640", "accent": "#66E1EB", "ink": "#EDF4FF"}),
        Object.freeze({"key": "ember", "label": "琥珀", "dark": true, "workspace": "#211B20", "surface": "#33292D", "accent": "#FFA566", "ink": "#FFEFEB"}),
        Object.freeze({"key": "cobalt", "label": "深海", "dark": true, "workspace": "#0C1528", "surface": "#172640", "accent": "#72ADFF", "ink": "#E8F2FF"}),
        Object.freeze({"key": "ink", "label": "墨黑", "dark": true, "workspace": "#111111", "surface": "#282828", "accent": "#F5F5F5", "ink": "#F5F5F5"})
    ])
    readonly property var ids: ["system"].concat(entries.map(entry=>entry.key))
    readonly property bool systemDark: Qt.styleHints.colorScheme === Qt.Dark
    function effective(value, dark) {
        return value !== "system" && ids.includes(value) ? value : (dark ? "dusk" : "iris")
    }
    function mix(base, tint, ratio) {
        const c=Qt.color(tint)
        return Qt.tint(base,Qt.rgba(c.r,c.g,c.b,ratio))
    }
    function roles(key) {
        // Iris retains the approved per-role colors in Theme.qml.
        if (key==="iris") return {}
        const p=entries.find(entry=>entry.key===key)
        if (!p) return {}
        const dark=p.dark, bg=p.workspace, face=p.surface, text=p.ink, accent=p.accent
        const mono=key==="ink" || key==="paper"
        const muted=mix(text,face,dark ? .22 : .24)
        const edge=mix(face,text,dark ? .24 : .17)
        const soft=mix(face,accent,dark ? .15 : .10)
        const selected=mix(face,accent,dark ? .29 : .20)
        const contrast=dark ? bg : face
        const bar=dark ? accent : text
        const hint=mix(contrast,bar,.06)
        const danger=mono ? text : (dark ? "#FF9C9F" : "#B7374F")
        // The artwork plane stays white even with a dark control palette.
        const guide=dark ? mix(accent,bg,.55) : accent
        const colors={
            workspace:bg, surface:face, accent:accent, ink:text, inkToolbar:bar,
            contrastInk:contrast, pressedInk:mix(text,accent,.24), toolSelected:mix(bar,contrast,.10),
            dockHover:mix(bar,contrast,.12), dockInk:contrast, ringCenter:bar,
            ringCenterSub:hint, ringTab:bar, ringPreviewInk:text, ringNumber:accent,
            sector:mix(face,accent,dark ? .085 : .055), sectorHot:selected, sectorDivider:face,
            helpChipBg:soft, helpChipInk:dark ? text : bar, groupHover:accent, gestureIcon:accent,
            inputFocus:accent, curveGuide:accent, ringGuide:mix(face,accent,.56),
            toolbarBadge:mix(face,accent,.45), dot:edge, divider:edge,
            danger:danger, dangerText:danger, dangerStrong:danger, warning:danger,
            dangerHover:mix(danger,text,.20), dangerTint:mix(face,danger,.14), dangerWash:mix(face,danger,.18),
            selectionOutline:guide, selectionActive:mix("#FFFFFF",guide,.47),
            selectionHandle:mix("#FFFFFF",guide,.15), pathPreview:guide, smartGuide:guide,
            windowControlInk:dark ? guide : muted, originGuide:mix("#FFFFFF",guide,.68), guideBadge:guide, guideText:"#FFFFFF",
            geometryCenter:mono ? "#151515" : "#D3262E", controlAlternate:mono ? guide : "#226BA5",
            toolBadgeText:"#FFFFFF", invalidCut:mono ? guide : "#B7374F",
            shadowInk:"#111111", dialogShade:"#49000000", cropShade:"#70000000",
            shadowSoft:"#1F000000", shadowBoard:"#26000000"
        }
        for (const role of ["ringLabel","toolbarText","searchInk","attributeInk","exportInk"])
            colors[role]=text
        for (const role of ["inkSoft","inkMuted","labelSoft","groupInk","exportMuted","secondaryMuted"])
            colors[role]=muted
        for (const role of ["fillBorder","inputOutline","headerBorder","menuBorder","frameBorder","attributeBorder","railBorder","thinBorder"])
            colors[role]=edge
        for (const role of ["exportSelected","buttonHover","cancelHover","toastBackground"])
            colors[role]=soft
        return colors
    }
}
