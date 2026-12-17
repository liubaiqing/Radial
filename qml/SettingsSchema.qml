pragma Singleton
import QtQml

QtObject {
    readonly property var defaults: Object.freeze({
        theme:"system",
        cursorSize:28,
        cursorFollow:true,
        cursorBadges:true,
        snapMarkers:true,
        cursorContrast:false,
        liveParameters:true,
        snap:false,
        guides:true,
        snapPoints:true,
        showGrid:false,
        snapGrid:false,
        snapPixels:false,
        snapTolerance:6,
        gridStep:8,
        wheelZoom:false,
        hold:240,
        gap:320,
        exportFolder:"",
        exportNaming:"timestamp",
        exportFormat:"svg",
        exportDpi:192,
        exportTransparent:false,
        shortcutOverrides:"{}",
        recentProjects:"[]"
    })
    readonly property var flags: Object.keys(defaults).filter(k=>typeof defaults[k]==="boolean")
    readonly property var keys: flags.concat(Object.keys(ranges),Object.keys(choices),["exportFolder"])
    function valid(key,value) {
        if (!keys.includes(key)) return false
        if (flags.includes(key)) return typeof value==="boolean"
        if (ranges[key]) return Number.isInteger(value) && value>=ranges[key][0] && value<=ranges[key][1]
        if (choices[key]) return choices[key].includes(value)
        return key==="exportFolder" && typeof value==="string" && (!value || value.startsWith("file:///"))
    }
    function options(key) {
        const labels={"timestamp":"日期和时间","compact-time":"紧凑日期和时间","project-board":"工程名与画板号"}
        return choices[key].map(v=>({text:key==="exportDpi"?v+" DPI":(labels[v] || v.toUpperCase()),value:v}))
    }
    readonly property var ranges: ({hold:[120,800],gap:[160,900],gridStep:[1,256],snapTolerance:[1,24]})
    readonly property var choices: ({cursorSize:[22,28,36],theme:ThemeCatalog.ids,exportNaming:["timestamp","compact-time","project-board"],exportFormat:["png","svg","pdf","jpg"],exportDpi:[96,192,300]})
}
