import QtQuick

QtObject {
    required property QtObject prefsRef
    property QtObject boardItemRef: null
    property QtObject ringHostRef: null
    property real viewportWidth: 0
    property real viewportHeight: 0
    property bool editingActive: boardBusy || pathCount>0 || croppingExport
    property bool modalEditing: false
    property bool fineTune: false
    property bool boardBusy: false
    property var setInspectorOpen: (open) => { inspectorOpen=open }
    property var placeComponent: null
    onCurrentToolChanged: editor.workspaceChanged()
    onZoomPercentChanged: editor.workspaceChanged()
    onPanXChanged: editor.workspaceChanged()
    onPanYChanged: editor.workspaceChanged()
    onInspectorTabChanged: editor.workspaceChanged()
    onInspectorOpenChanged: editor.workspaceChanged()
    readonly property bool hasSelection: editor.hasSelection
    property real zoomPercent: 100
    property real panX: 0
    property real panY: 0
    property string currentTool: "select"
    property bool croppingExport: false
    property string inspectorTab: "style"
    property bool inspectorOpen: false
    property int pathCount: 0
    readonly property var shortcutDefinitions: [
        {id:"select", label:"选择工具", group:"绘图", key:Qt.Key_V},
        {id:"pen", label:"折线工具", group:"绘图", key:Qt.Key_P},
        {id:"text", label:"文字工具", group:"绘图", key:Qt.Key_T},
        {id:"rect", label:"矩形工具", group:"绘图", key:Qt.Key_M},
        {id:"ellipse", label:"椭圆工具", group:"绘图", key:Qt.Key_L},
        {id:"hand", label:"抓手工具", group:"绘图", key:Qt.Key_H},
        {id:"zoomIn", label:"放大", group:"画布", key:Qt.ControlModifier | Qt.Key_Equal, repeats:true},
        {id:"zoomOut", label:"缩小", group:"画布", key:Qt.ControlModifier | Qt.Key_Minus, repeats:true},
        {id:"fit", label:"适应窗口", group:"画布", key:Qt.ControlModifier | Qt.Key_0, repeats:true},
        {id:"actual", label:"实际大小", group:"画布", key:Qt.ControlModifier | Qt.Key_1, repeats:true},
        {id:"new", label:"新建工程", group:"工程", key:Qt.ControlModifier | Qt.Key_N},
        {id:"open", label:"打开工程", group:"工程", key:Qt.ControlModifier | Qt.Key_O},
        {id:"save", label:"保存工程", group:"工程", key:Qt.ControlModifier | Qt.Key_S},
        {id:"saveAs", label:"另存工程", group:"工程", key:Qt.ControlModifier | Qt.ShiftModifier | Qt.Key_S},
        {id:"settings", label:"设置", group:"工程", key:Qt.ControlModifier | Qt.Key_Comma},
        {id:"undo", label:"撤销", group:"编辑", key:Qt.ControlModifier | Qt.Key_Z},
        {id:"redo", label:"重做", group:"编辑", key:Qt.ControlModifier | Qt.ShiftModifier | Qt.Key_Z, alternate:Qt.ControlModifier | Qt.Key_Y},
        {id:"copy", label:"复制", group:"编辑", key:Qt.ControlModifier | Qt.Key_C},
        {id:"cut", label:"剪切", group:"编辑", key:Qt.ControlModifier | Qt.Key_X},
        {id:"paste", label:"粘贴", group:"编辑", key:Qt.ControlModifier | Qt.Key_V},
        {id:"duplicate", label:"创建副本", group:"编辑", key:Qt.ControlModifier | Qt.Key_D},
        {id:"group", label:"编组", group:"编辑", key:Qt.ControlModifier | Qt.Key_G},
        {id:"ungroup", label:"取消编组", group:"编辑", key:Qt.ControlModifier | Qt.ShiftModifier | Qt.Key_G},
        {id:"selectAll", label:"全选", group:"编辑", key:Qt.ControlModifier | Qt.Key_A},
        {id:"remove", label:"删除", group:"编辑", key:Qt.Key_Delete},
        {id:"search", label:"搜索元件", group:"编辑", key:Qt.ControlModifier | Qt.Key_K}
    ]
    readonly property var shortcutOverrides: {
        try {
            return JSON.parse(prefsRef.shortcutOverrides) || {};
        } catch (error) {
            return {};
        }
    }
    readonly property var configuredShortcuts: {
        const result = {};
        for (const entry of shortcutDefinitions) {
            const saved = shortcutOverrides[entry.id];
            result[entry.id] = saved && rkey.canAssignShortcut(saved) ? saved : entry.key;
        }
        return result;
    }
    function actionForShortcut(combo) {
        return shortcutDefinitions.find(entry => configuredShortcuts[entry.id] === combo ||
                (configuredShortcuts[entry.id] === entry.key && entry.alternate === combo));
    }
    function assignShortcut(id, key, modifiers) {
        const combo = rkey.shortcutCombination(key, modifiers);
        if (!rkey.canAssignShortcut(combo))
            return "此按键由三环手势、画布导航或系统使用，请选择其他组合。";
        const conflict = actionForShortcut(combo);
        if (conflict && conflict.id !== id)
            return "此快捷键已用于「" + conflict.label + "」。";
        const overrides = Object.assign({}, shortcutOverrides);
        if (shortcutDefinitions.find(entry => entry.id === id).key === combo)
            delete overrides[id];
        else
            overrides[id] = combo;
        prefsRef.shortcutOverrides = JSON.stringify(overrides);
        return "";
    }
    function shortcutLabel(id) {
        const entry = shortcutDefinitions.find(candidate => candidate.id === id);
        const combo = configuredShortcuts[id];
        return rkey.shortcutText(combo) + (combo === entry.key && entry.alternate
               ? " / " + rkey.shortcutText(entry.alternate) : "");
    }
    // Explicit workspace commands share the same controls and validation as the UI.
    function dispatch(r) {
        const action=r.action || "get"
        const error=message => ({ok:false,error:message})
        if (boardBusy && action!=="get") return error("请先结束当前拖动")
        if (r.op==="view") {
            if (croppingExport && action!=="get") return error("请先结束导出预览")
            if (action==="fit") fitWindow()
            else if (action==="center") centerOrigin()
            else if (action==="actual") resetView(false)
            else if (action==="set") {
                for (const k of ["zoom","panX","panY"])
                    if (r[k]!==undefined && !Number.isFinite(r[k])) return error("需要有效数字 "+k)
                if (r.zoom!==undefined && (r.zoom<1 || r.zoom>1600)) return error("缩放范围为 1–1600")
                if (r.panel!==undefined && !["closed","style","layers"].includes(r.panel)) return error("面板无效")
                if (r.fineTune!==undefined && typeof r.fineTune!=="boolean") return error("fineTune 需要布尔值")
                if (r.zoom!==undefined) zoomBy(r.zoom/zoomPercent)
                if (r.panX!==undefined) panX=r.panX
                if (r.panY!==undefined) panY=r.panY
                if (r.fineTune!==undefined) {
                    if (boardItemRef) boardItemRef.fineTune=r.fineTune
                    else fineTune=r.fineTune
                }
                if (r.panel!==undefined) {
                    if (r.panel!=="closed") inspectorTab=r.panel
                    setInspectorOpen(r.panel!=="closed")
                }
            } else if (action!=="get") return error("未知视图操作")
            return {ok:true,zoom:zoomPercent,panX:panX,panY:panY,width:viewportWidth,height:viewportHeight,
                    origin:[viewportWidth/2+panX,viewportHeight/2+panY],fineTune:boardItemRef ? boardItemRef.fineTune : fineTune,
                    panel:inspectorOpen ? inspectorTab : "closed",crop:croppingExport}
        }
        if (r.op==="settings") {
            if (action==="get" && r.fields!==undefined) return error("查询不可写入设置")
            const keys=SettingsSchema.keys
            if (!["get","set"].includes(action) || (action==="set" && r.fields===undefined) ||
                (r.fields!==undefined && (!r.fields || typeof r.fields!=="object" || Array.isArray(r.fields))))
                return error("设置需要 fields 对象")
            const changes=r.fields || {}
            for (const k of Object.keys(changes)) {
                if (!SettingsSchema.valid(k,changes[k])) return error("无效设置 "+k)
            }
            for (const k of Object.keys(changes)) prefsRef[k]=changes[k]
            const values={}
            for (const k of keys) values[k]=k==="exportFolder"?prefsRef[k].toString():prefsRef[k]
            const defaults={}
            for (const k of keys) defaults[k]=SettingsSchema.defaults[k]
            return {ok:true,effectiveTheme:ThemeCatalog.effective(prefsRef.theme,ThemeCatalog.systemDark),values:values,defaults:defaults,ranges:SettingsSchema.ranges,choices:SettingsSchema.choices}
        }
        if (r.op==="shortcuts") {
            if (action==="reset") prefsRef.shortcutOverrides="{}"
            else if (action==="set") {
                if (!shortcutDefinitions.some(s=>s.id===r.id)) return error("未知快捷键")
                const problem=assignShortcut(r.id,r.code,r.modifiers)
                if (problem) return error(problem)
            } else if (action!=="get") return error("未知快捷键操作")
            return {ok:true,bindings:shortcutDefinitions.map(s=>({id:s.id,label:s.label,key:shortcutLabel(s.id)}))}
        }
        if (r.op==="tool") {
            const names=["select","hand","cut","cutBordered","text","formula","rect","ellipse","pen","line","arrow","curve","arc","spline","cubic","place"]
            if (!boardItemRef && (action==="finish" || action==="cancel" || (action==="set" && r.name==="place")))
                return error("当前工作区未连接绘制会话")
            if (action==="finish") boardItemRef.finishPendingPath()
            else if (action==="cancel") { boardItemRef.cancelPending(); currentTool="select" }
            else if (action==="set") {
                if (!names.includes(r.name)) return error("工具无效")
                if (r.name==="place") {
                    if (!r.symbol || !editor.command({op:"catalog",name:r.symbol}).ok) return error("元件无效")
                    const sides=r.sides===undefined?5:r.sides
                    if (!Number.isInteger(sides) || sides<3 || sides>editor.maxPolygonSides) return error("边数无效")
                    boardItemRef.polygonSides=sides
                    placeComponent(r.symbol)
                } else currentTool=r.name
            } else if (action!=="get") return error("未知工具操作")
            return {ok:true,name:currentTool,tools:names,points:pathCount,symbol:currentTool==="place"?boardItemRef.pendingSymbol:""}
        }
        if (r.op==="ring") {
            if (!ringHostRef) return error("当前工作区未连接轮盘")
            if (action!=="get" && modalEditing)
                return error("请先完成当前对话框")
            if (action==="close") ringHostRef.cancel()
            else if (action==="open") {
                if (!["main","library","object"].includes(r.name)) return error("轮盘无效")
                if (r.subject==="我的") ringHostRef.refreshLocal()
                if (r.subject!==undefined && !ringHostRef.subjects.includes(r.subject)) return error("学科无效")
                ringHostRef.cancel()
                ringHostRef.togglePinned(r.name,Qt.point(viewportWidth/2,viewportHeight/2))
                if (r.subject) ringHostRef.pickSubject(r.subject)
            } else if (action==="wheel" && ringHostRef.opened && Number.isFinite(r.delta)) ringHostRef.wheel(r.delta)
            else if (action===ringHostRef.subAction && ringHostRef.opened && ringHostRef.subEntryIndex>=0 && Number.isInteger(r.index) &&
                     r.index>=0 && r.index<ringHostRef.subChoices.length) ringHostRef.selectSubtool(r.index)
            else if (action==="pick" && ringHostRef.opened && Number.isInteger(r.index) &&
                     r.index>=0 && r.index<ringHostRef.entries.length && ringHostRef.entries[r.index] && ringHostRef.entries[r.index].action)
                ringHostRef.execute(ringHostRef.ringName,ringHostRef.entries[r.index])
            else if (action!=="get") return error("轮盘操作无效")
            return {ok:true,opened:ringHostRef.opened,name:ringHostRef.ringName,subject:ringHostRef.subject,
                    cuts:ringHostRef.opened && ringHostRef.subAction==="cut" ? ringHostRef.cutChoices.map((c,i)=>({index:i,label:c.name,tool:c.tool})) : [],
                    curves:ringHostRef.opened && ringHostRef.subAction==="curve" && ringHostRef.subEntryIndex>=0 ? ringHostRef.curveChoices.map((c,i)=>({index:i,label:c.name,tool:c.tool})) : [],
                    entries:ringHostRef.entries.map((e,i)=>e ? {index:i,label:e.label,action:e.action} : null)}
        }
        return error("未知操作")
    }
    function centerOrigin() {
        panX = panY = 0
    }
    function fitWindow() {
        if (boardBusy || croppingExport) return
        setInspectorOpen(false)
        resetView(true, true)
    }
    function resetView(fit, explicitFit = false) {
        zoomPercent = 100
        centerOrigin()
        if (!fit || viewportWidth <= 0 || viewportHeight <= 0) return
        const bounds = editor.contentBounds()
        if (bounds.width <= 0 || bounds.height <= 0) return
        // Keep startup and board switching at natural size for small drawings.
        const marginX = explicitFit ? 88 : 20
        const marginY = explicitFit ? (hasSelection ? 182 : 124) : 20
        const scale = Math.min(explicitFit ? 16 : 1, (viewportWidth-2*marginX)/bounds.width,
                               (viewportHeight-2*marginY)/bounds.height)
        zoomPercent = Math.max(1, scale*100)
        panX = -(bounds.x+bounds.width/2)*zoomPercent/100
        panY = -(bounds.y+bounds.height/2)*zoomPercent/100
    }
    function zoomBy(factor, x = 0, y = 0) {
        const next = Math.max(1, Math.min(1600, zoomPercent * factor))
        panX = x + (panX - x) * next / zoomPercent
        panY = y + (panY - y) * next / zoomPercent
        zoomPercent = next
    }
}
