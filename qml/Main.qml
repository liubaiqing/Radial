import QtQuick
import QtQuick.Window
import QtQuick.Layouts
import QtCore
import QtQuick.Controls as Controls

Window {
    id: window
    width: 1600
    height: 1000
    minimumWidth: 1100
    minimumHeight: 720
    visible: true
    title: qsTr("迹线 Trace")
    flags: Qt.Window | Qt.FramelessWindowHint
    color: "transparent"

    // ---- 界面状态（业务真相在 C++ 后端，这里只放纯界面状态）----
    property real zoomPercent: 100
    property real panX: 0
    property real panY: 0
    property bool spaceDown: false
    Settings {
        id: prefs
        objectName: "tracePreferences"
        property alias snap: window.snapOn
        property bool guides: true
        property bool snapPoints: true
        property bool snapGrid: false
        property bool snapPixels: false
        property int snapTolerance: 6
        property int gridStep: 8
        property bool wheelZoom: false
        property int hold: 240
        property int gap: 320
        property url exportFolder: ""
        property string exportNaming: "timestamp"
        property string exportFormat: "svg"
        property int exportDpi: 192
        property bool exportTransparent: false
        property string shortcutOverrides: "{}"
        property string recentProjects: "[]"
    }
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
            return JSON.parse(prefs.shortcutOverrides) || {};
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
        prefs.shortcutOverrides = JSON.stringify(overrides);
        return "";
    }
    function shortcutLabel(id) {
        const entry = shortcutDefinitions.find(candidate => candidate.id === id);
        const combo = configuredShortcuts[id];
        return rkey.shortcutText(combo) + (combo === entry.key && entry.alternate
               ? " / " + rkey.shortcutText(entry.alternate) : "");
    }
    function runShortcut(id) {
        switch (id) {
        case "zoomIn": zoomBy(1.25); break;
        case "zoomOut": zoomBy(0.8); break;
        case "fit": fitWindow(); break;
        case "actual": resetView(false); break;
        case "settings": preferences.open(); break;
        case "new": fileMenu.create(); break;
        case "open": fileMenu.chooseProjectFile(); break;
        case "save": case "saveAs": fileMenu.save(id === "saveAs"); break;
        case "undo": editor.undo(); break;
        case "redo": editor.redo(); break;
        case "copy": case "cut": case "paste":
            editor.command({op: "clipboard."+id}); break;
        case "duplicate": editor.command({op:"selection.duplicate"}); break;
        case "group": case "ungroup": editor.command({op:id}); break;
        case "selectAll": case "remove": {
            const all = id === "selectAll";
            const ids = editor.command({op:"list"}).items.filter(i => !i.locked && i.visible !== false && (all || i.selected)).map(i => i.id);
            editor.command({op:all ? "select" : "remove", ids:ids});
            break;
        }
        case "search": searchPanel.refresh(""); openPanel = "search"; break;
        default: currentTool = id;
        }
    }
    PreferencesDialog {
        id: preferences
        settings: prefs
        backend: editor
        shortcutSource: window
        onClosed: root.forceActiveFocus()
    }
    // Explicit workspace commands share the same controls and validation as the UI.
    function cliWorkspace(r) {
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
                if (r.fineTune!==undefined) boardItem.fineTune=r.fineTune
                if (r.panel!==undefined) {
                    if (r.panel!=="closed") inspectorTab=r.panel
                    setInspectorOpen(r.panel!=="closed")
                }
            } else if (action!=="get") return error("未知视图操作")
            return {ok:true,zoom:zoomPercent,panX:panX,panY:panY,width:width,height:height,
                    origin:[work.viewOrigin.x,work.viewOrigin.y],fineTune:boardItem.fineTune,
                    panel:inspectorOpen ? inspectorTab : "closed",crop:croppingExport}
        }
        if (r.op==="settings") {
            const flags=["snap","guides","snapPoints","snapGrid","snapPixels","wheelZoom","exportTransparent"]
            const ranges={hold:[120,800],gap:[160,900],gridStep:[1,256],snapTolerance:[1,24]}
            const choices={exportNaming:["timestamp","compact-time","project-board"],exportFormat:["png","svg","pdf","jpg"],exportDpi:[96,192,300]}
            const keys=flags.concat(Object.keys(ranges),Object.keys(choices),["exportFolder"])
            if (!["get","set"].includes(action) || (action==="set" && r.fields===undefined) ||
                (r.fields!==undefined && (!r.fields || typeof r.fields!=="object" || Array.isArray(r.fields))))
                return error("设置需要 fields 对象")
            const changes=r.fields || {}
            for (const k of Object.keys(changes)) {
                const v=changes[k]
                if (!keys.includes(k) || (flags.includes(k) && typeof v!=="boolean") ||
                    (ranges[k] && (!Number.isInteger(v) || v<ranges[k][0] || v>ranges[k][1])) ||
                    (choices[k] && !choices[k].includes(v)) ||
                    (k==="exportFolder" && (typeof v!=="string" || (v && !v.startsWith("file:///")))))
                    return error("无效设置 "+k)
            }
            for (const k of Object.keys(changes)) prefs[k]=changes[k]
            const values={}
            for (const k of keys) values[k]=k==="exportFolder"?prefs[k].toString():prefs[k]
            return {ok:true,values:values,ranges:ranges,choices:choices}
        }
        if (r.op==="shortcuts") {
            if (action==="reset") prefs.shortcutOverrides="{}"
            else if (action==="set") {
                if (!shortcutDefinitions.some(s=>s.id===r.id)) return error("未知快捷键")
                const problem=assignShortcut(r.id,r.code,r.modifiers)
                if (problem) return error(problem)
            } else if (action!=="get") return error("未知快捷键操作")
            return {ok:true,bindings:shortcutDefinitions.map(s=>({id:s.id,label:s.label,key:shortcutLabel(s.id)}))}
        }
        if (r.op==="tool") {
            const names=["select","hand","cut","text","formula","rect","ellipse","pen","line","arrow","curve","arc","spline","cubic","place"]
            if (action==="finish") boardItem.finishPendingPath()
            else if (action==="cancel") { boardItem.cancelPending(); currentTool="select" }
            else if (action==="set") {
                if (!names.includes(r.name)) return error("工具无效")
                if (r.name==="place") {
                    if (!r.symbol || !editor.command({op:"catalog",name:r.symbol}).ok) return error("元件无效")
                    const sides=r.sides===undefined?5:r.sides
                    if (!Number.isInteger(sides) || sides<3 || sides>editor.maxPolygonSides) return error("边数无效")
                    boardItem.polygonSides=sides
                    placeComponent(r.symbol)
                } else currentTool=r.name
            } else if (action!=="get") return error("未知工具操作")
            return {ok:true,name:currentTool,tools:names,points:pathCount,symbol:currentTool==="place"?boardItem.pendingSymbol:""}
        }
        if (r.op==="ring") {
            if (action==="close") ringHost.cancel()
            else if (action==="open") {
                if (!["main","library","object"].includes(r.name)) return error("轮盘无效")
                if (r.subject!==undefined && !["常用","物理","数学","化学"].includes(r.subject)) return error("学科无效")
                ringHost.cancel()
                ringHost.togglePinned(r.name,Qt.point(width/2,height/2))
                if (r.subject) ringHost.pickSubject(r.subject)
            } else if (action==="wheel" && ringHost.opened && Number.isFinite(r.delta)) ringHost.wheel(r.delta)
            else if (action==="curve" && ringHost.opened && ringHost.curveEntryIndex>=0 && Number.isInteger(r.index) &&
                     r.index>=0 && r.index<ringHost.curveChoices.length) ringHost.selectCurve(r.index)
            else if (action==="pick" && ringHost.opened && Number.isInteger(r.index) &&
                     r.index>=0 && r.index<ringHost.entries.length && ringHost.entries[r.index] && ringHost.entries[r.index].action)
                ringHost.execute(ringHost.ringName,ringHost.entries[r.index])
            else if (action!=="get") return error("轮盘操作无效")
            return {ok:true,opened:ringHost.opened,name:ringHost.ringName,subject:ringHost.subject,
                    curves:ringHost.opened && ringHost.curveEntryIndex>=0 ? ringHost.curveChoices.map((c,i)=>({index:i,label:c.name,tool:c.tool})) : [],
                    entries:ringHost.entries.map((e,i)=>e ? {index:i,label:e.label,action:e.action} : null)}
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
        if (!fit || work.width <= 0 || work.height <= 0) return
        const bounds = editor.contentBounds()
        if (bounds.width <= 0 || bounds.height <= 0) return
        // Keep startup and board switching at natural size for small drawings.
        const marginX = explicitFit ? 88 : 20
        const marginY = explicitFit ? (hasSelection ? 182 : 124) : 20
        const scale = Math.min(explicitFit ? 16 : 1, (work.width-2*marginX)/bounds.width,
                               (work.height-2*marginY)/bounds.height)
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
    onClosing: function(close) {
        if (editor.dirty() && !editor.flushDraft()) {
            close.accepted = false
            showHint = "草稿保存失败，请先另存工程"
        } else if (!editor.dirty()) editor.flushDraft()
    }
    onOpenPanelChanged: {
        if (openPanel !== "file" && fileMenu.visible) fileMenu.close()
        layersOn = openPanel === "layers"
        appearanceOn = openPanel === "style"
        if (!["text","search"].includes(openPanel) && !preferences.visible) root.forceActiveFocus()
    }
    Connections {
        target: editor
        function onHintChanged() { window.showHint = editor.hint }
        function onDocumentReplaced() {
            deletePrompt.close()
            objectMenu.close()
            boardItem.cancelPending()
            layersPanel.resetInteraction()
            editor.clearPartSelection()
            window.croppingExport = false
            strokePopup.close()
            window.openPanel = ""
            window.resetView(false)
            window.currentTool = "select"
        }
        function onBoardsChanged() {
            if (deletePrompt.boardIndex >= 0) deletePrompt.close()
            objectMenu.close()
            layersPanel.resetInteraction()
            strokePopup.close()
            lineColor.close()
            window.resetView(true)
        }
        function onPartPreviewChanged() { window.partSelection = editor.partInfo() }
        function onChanged() {
            window.partSelection = editor.partInfo()
            const selection = editor.selectionInfo()
            if (window.objectSelection.id !== selection.id || window.objectSelection.count !== selection.count)
                boardItem.locked = false
            window.objectSelection = selection
            if (!window.strokeConfig && strokePopup.visible) strokePopup.close()
            if (window.inspectorTab==="layers") layersPanel.refresh()
            if (window.appearanceOn && !editor.hasSelection) window.openPanel = ""
        }
    }
    property bool croppingExport: false
    property string currentTool: "select"
    property string activeRing: ""
    property bool snapOn: false
    property bool layersOn: false
    property bool appearanceOn: false
    property bool hasSelection: editor.hasSelection
    property var pendingTextPoint: Qt.point(0, 0)
    property point cursorPos: Qt.point(800, 500)
    property bool boardBusy: boardItem.dragging
    property string showHint: ""
    property string openPanel: ""
    readonly property bool floatingPanelOpen: ["export", "search", "text"].includes(openPanel)
    property int heldModifiers: 0
    readonly property bool shiftHeld: (heldModifiers & Qt.ShiftModifier) !== 0
    readonly property bool ctrlHeld: (heldModifiers & Qt.ControlModifier) !== 0
    readonly property bool altHeld: (heldModifiers & Qt.AltModifier) !== 0
    property int pathCount: 0
    readonly property string drawingHint: {
        switch (currentTool) {
        case "cut": return hasSelection ? "拖线预览 · 松开切割并分开" : "请先选中图形，再使用切割"
        case "curve": return !pathCount ? "点击起点或拖出曲线" : pathCount % 2 ? "点击控制点" : "点击终点完成一段"
        case "cubic": return "点击落锚点，拖动调切线"
        case "spline": return "依次点击曲线经过的点"
        case "arc": return !pathCount ? "点击圆弧起点" : pathCount % 2 ? "点击弧上经过点" : "点击终点完成一段"
        case "pen": return pathCount ? "点击添加折点" : "点击起点或拖出首段"
        default: return ""
        }
    }
    readonly property bool showModifierHint: (heldModifiers !== 0 || drawingHint || boardItem.endpointDrag) && !preferences.visible && !polygonPrompt.visible &&
        !deletePrompt.visible && !floatingPanelOpen && !objectMenu.visible && !fileMenu.visible && !layersPanel.menuOpen &&
        !boardNavigation.menuOpen && !croppingExport && !strokePopup.visible && !lineColor.visible &&
        (!ringHost.opened || ringHost.pinned) && !ringHost.curveMenu &&
        (!activeFocusItem || activeFocusItem.cursorPosition === undefined)
    property string inspectorTab: "style"
    property bool inspectorOpen: false
    property bool collapseOnRelease: false
    function finishOutsideClick() {
        if (collapseOnRelease) setInspectorOpen(false)
    }
    function insideInspector(point) {
        function contains(item) {
            return item.visible && item.contains(item.mapFromItem(null, point.x, point.y))
        }
        if (contains(inspector) || contains(inspectorToggle)) return true
        // Qt places inspector editors on the window overlay.
        return [strokePopup, lineColor, stylePanel.colorPopup, layersPanel.layerMenu, layersPanel.deleteDialog]
            .some(popup => popup.visible && contains(popup.contentItem.parent))
    }
    function setInspectorOpen(open) {
        collapseOnRelease = false
        if (inspectorOpen === open) return
        if (!open) layersPanel.resetInteraction()
        inspectorOpen = open
        if (open) {
            if (inspectorTab === "layers") layersPanel.refresh()
            else stylePanel.refresh()
        }
    }
    property var partSelection: ({})
    property var objectSelection: ({})
    readonly property string rotationText: objectSelection.count === 1
        ? "∠ " + Number(Number(objectSelection.rotation).toFixed(2)) + "°" : ""
    readonly property var strokeConfig: boardItem.fineTune ? partSelection.style : objectSelection.outlineStyle
    function editStroke(fields) {
        return boardItem.fineTune ? editor.editPart(fields) : editor.editObjectStroke(fields)
    }
    function previewStroke(fields) {
        editor.previewPropertyAdjustment(boardItem.fineTune ? "part" : "outline",fields)
    }
    function placeComponent(name) {
        boardItem.pendingSymbol = name
        currentTool = "place"
        showHint = "已取用「" + name + "」，移动查看预览，单击或拖动后松开放置。Esc 取消。"
    }
    function showStroke(part, source) {
        if (!strokeConfig) return
        const p=source.mapToItem(root,0,source.height+7)
        strokeEditor.mode=part
        strokePopup.x=Math.min(root.width-strokePopup.width-12,Math.max(12,p.x))
        strokePopup.y=Math.min(root.height-strokePopup.height-14,p.y)
        strokePopup.open()
    }
    property var selfTestResults: []
    readonly property bool settingsOpen: preferences.visible
    readonly property point ringCenterProbe: Qt.point(ringHost.ringOrigin.x+ringHost.ringSize/2,ringHost.ringOrigin.y+ringHost.ringSize/2)
    property bool ringOpenedProbe: ringHost.opened

    onActiveChanged: if (!active) {
        if (ringHost.pinned) ringHost.pinnedKeyDown = false
        else ringHost.cancel()
        spaceDown = false
        heldModifiers = 0
    }
    onShowHintChanged: if (showHint !== "") hintTimer.restart()
    Timer {
        id: hintTimer
        interval: 2600
        onTriggered: window.showHint = ""
    }
    property string documentName: editor.documentName

    // 离屏截图与自动化测试用：直接在指针处展开某个环
    function openDemoRing(name, x, y) {
        ringHost.demoFrozen = true;
        ringHost.ringName = name;
        ringHost.objectsSelected = true;
        ringHost.cursor = Qt.point(x === undefined ? window.width * 0.42 : x,
                                   y === undefined ? window.height * 0.56 : y);
        ringHost.anchor = ringHost.cursor;
        ringHost.opened = true;
        ringHost.hot = -1;
        ringHost.shift = 0;
        ringHost.shiftTo = 0;
    }
    function demoSetaSubject(subject) {
        ringHost.pickSubject(subject);
    }
    function demoWheel(delta) {
        ringHost.wheel(delta);
    }
    function demoHot(index) {
        ringHost.digit(index);
    }
    function startSelfTest() { selfTestResults = runSelfTest(); }
    function cancelRingProbe() { ringHost.cancel(); }
    function curveChoicePoint(index) {
        const angle = (ringHost.curveBoundary(index)+ringHost.curveBoundary(index+1))/2
        const radius = 190 * ringHost.scaleFactor
        return Qt.point(ringCenterProbe.x+Math.sin(angle)*radius,ringCenterProbe.y-Math.cos(angle)*radius)
    }

    // 自检：覆盖三环状态机、扇区执行、转鼓、切割、编组。--selftest 时调用
    function runSelfTest() {
        const results = [];
        function check(name, ok, detail) {
            results.push({ name: name, ok: !!ok, detail: detail === undefined ? "" : String(detail) });
        }

        check("操作环只保留选择、文字、切割",
              ringHost.mainEntries.map(entry => entry ? entry.action : "").join("/") === "select////text/cut//");
        check("对象环 8 项", ringHost.objectEntries.length === 8, ringHost.objectEntries.length);
        check("元件环常用仅显示五种绘图工具",
              ringHost.commonTools.map(entry => entry.action).join("/") === "pen/curve/line/arrow/ellipse");
        check("元件分类 11 组", editor.subjectOrder().length === 11, editor.subjectOrder().length);

        // 长按 → 操作环 → 数字选扇区 → 执行
        ringHost.cancel();
        window.currentTool = "select";
        ringHost.beginPress();
        ringHost.openRing();
        check("长按开操作环", ringHost.opened && ringHost.ringName === "main", ringHost.ringName);
        ringHost.digit(3);
        ringHost.endPress();
        check("操作环空扇区不执行命令", ringHost.hot === -1 && window.currentTool === "select");

        function openCommon() {
            ringHost.cancel();
            ringHost.beginPress();
            ringHost.endPress();
            ringHost.beginPress();
            ringHost.openRing();
            ringHost.pickSubject("常用");
        }
        function commonPoint(index, radius) {
            const center = window.ringCenterProbe;
            const angle = index * 2 * Math.PI / ringHost.commonTools.length;
            const distance = radius * ringHost.scaleFactor;
            return Qt.point(center.x + distance*Math.sin(angle), center.y - distance*Math.cos(angle));
        }
        for (const index of [0, 2, 3, 4]) {
            openCommon();
            ringHost.digit(index);
            ringHost.endPress();
            check("常用工具唤起 " + ringHost.commonTools[index].label,
                  window.currentTool === ringHost.commonTools[index].action);
        }
        openCommon();
        ringHost.moveTo(commonPoint(1, 106));
        check("悬停曲线即展开二级轮盘",ringHost.curveMenu && ringHost.curveIndex === -1);
        ringHost.moveTo(commonPoint(1, 164));
        check("两级扇区的间隙保持展开",ringHost.curveMenu && ringHost.curveIndex === -1);
        ringHost.moveTo(window.curveChoicePoint(1));
        ringHost.endPress();
        check("松开 R 选中悬停的三次贝塞尔",window.currentTool === "cubic" && !ringHost.opened);
        openCommon();
        ringHost.moveTo(commonPoint(1, 106));
        ringHost.moveTo(commonPoint(2, 106));
        check("离开曲线时收起二级轮盘",!ringHost.curveMenu);
        ringHost.endPress();
        check("离开曲线后松键仍可选择主扇区",window.currentTool === "line");
        ringHost.togglePinned("library",Qt.point(350,350));
        ringHost.pickSubject("常用");
        ringHost.execute("library",ringHost.commonTools[1]);
        ringHost.selectCurve(3);
        check("固定元件环选曲线后保持展开",window.currentTool === "arc" && ringHost.pinned && !ringHost.curveMenu);

        // 轻点一次再长按 → 元件环
        ringHost.cancel();
        ringHost.beginPress();
        ringHost.endPress();
        ringHost.beginPress();
        ringHost.openRing();
        check("轻点后进元件环", ringHost.opened && ringHost.ringName === "library", ringHost.ringName);
        ringHost.cancel();

        // 连点两次再长按 → 对象环（需选区）
        editor.command({ op: "new" });
        const rect = editor.command({ op: "add", type: "rect", x: 100, y: 100, w: 200, h: 160 });
        editor.command({op:"add",type:"ellipse",x:20,y:20,w:30,h:30})
        editor.command({ op: "select", ids: [rect.id] });
        ringHost.cancel();
        ringHost.beginPress(); ringHost.endPress();
        ringHost.beginPress(); ringHost.endPress();
        ringHost.beginPress(); ringHost.openRing();
        check("两次轻点进对象环", ringHost.opened && ringHost.ringName === "object", ringHost.ringName);
        ringHost.digit(0);
        ringHost.endPress();
        check("对象环置顶可用", editor.command({op:"list"}).items.slice(-1)[0].id === rect.id, "");

        // 转鼓：滚一格产生 ±1 位移
        ringHost.ringName = "library";
        ringHost.subject = "化学";
        ringHost.openRing();
        ringHost.shift = 0; ringHost.shiftTo = 0;
        ringHost.wheel(-120);
        check("转鼓滚动产生位移", Math.abs(ringHost.shiftTo) >= 1, ringHost.shiftTo);

        // 环位置必须固定在按下点，指针移动只改热区
        ringHost.cancel();
        ringHost.cursor = Qt.point(420, 320);
        ringHost.beginPress();
        ringHost.openRing();
        const originBefore = ringHost.ringOrigin;
        ringHost.moveTo(Qt.point(420, 210));
        const originAfter = ringHost.ringOrigin;
        check("环固定在按下点不随指针移动",
              originBefore.x === originAfter.x && originBefore.y === originAfter.y,
              originBefore.x + "," + originBefore.y + " -> " + originAfter.x + "," + originAfter.y);
        check("正上方命中选择", ringHost.hot === 0, ringHost.hot);
        const directions = [[0,-1],[1,-1],[1,0],[1,1],[0,1],[-1,1],[-1,0],[-1,-1]];
        for (const kind of ["main","object","library"]) {
            ringHost.ringName = kind;
            if (kind === "library") { ringHost.pickSubject("物理"); ringHost.shift = 3; }
            const center = Qt.point(ringHost.ringOrigin.x + ringHost.ringSize/2, ringHost.ringOrigin.y + ringHost.ringSize/2);
            for (let i=0; i<8; ++i) {
                const p = directions[i];
                ringHost.moveTo(Qt.point(center.x+p[0]*100, center.y+p[1]*100));
                const expected = kind === "library" ? [3,4,8,9,10,0,1,2][i] : kind === "main" && !ringHost.mainEntries[i] ? -1 : i;
                check(kind+" 方位 "+(i+1),ringHost.hot === expected,ringHost.hot);
            }
            const boundary = Math.PI / 8;
            ringHost.moveTo(Qt.point(center.x + 115 * Math.sin(boundary), center.y - 115 * Math.cos(boundary)));
            check(kind+" 扇区间隙不命中", ringHost.hot === -1, ringHost.hot);
            ringHost.moveTo(center);
            check(kind+" 环心取消", ringHost.hot === -1, ringHost.hot);
        }
        ringHost.cancel();
        ringHost.cancel();

        // Halfway through one step the gate separates two different entries.
        ringHost.ringName = "library";
        ringHost.pickSubject("物理");
        ringHost.openRing();
        ringHost.shift = 0.5;
        const gateCenter = window.ringCenterProbe;
        const nearGate = (angle) => Qt.point(gateCenter.x + 115*Math.sin(angle), gateCenter.y - 115*Math.cos(angle));
        ringHost.moveTo(nearGate(9*Math.PI/8 - 0.08));
        const incoming = ringHost.hot;
        ringHost.moveTo(nearGate(9*Math.PI/8));
        check("滚动中的出入口间隙不命中", ringHost.hot === -1, ringHost.hot);
        ringHost.moveTo(nearGate(0));
        check("移动中的扇区间隙不命中", ringHost.hot === -1, ringHost.hot);
        ringHost.moveTo(nearGate(9*Math.PI/8 + 0.08));
        check("出入口两侧对应进出元件", incoming === 8 && ringHost.hot === 5, incoming + "/" + ringHost.hot);
        ringHost.shift = -0.5;
        ringHost.moveTo(nearGate(9*Math.PI/8 + 0.08));
        check("反向滚动跨过出入口", ringHost.hot === ringHost.entries.length - 1, ringHost.hot);
        ringHost.cancel();

        ringHost.ringName = "main";
        ringHost.openRing();
        ringHost.wheel(120);
        check("操作环空位保持固定", ringHost.shiftTo === 0 && ringHost.scrollProgress === 0);
        ringHost.cancel();

        for (const kind of ["object", "library"]) {
            ringHost.ringName = kind;
            if (kind === "library") ringHost.pickSubject("物理");
            ringHost.openRing();
            ringHost.wheel(120);
            check(kind + " 滚轮推动轮盘", ringHost.shiftTo === 1, ringHost.shiftTo);
            ringHost.shift = 1.5;
            const count = ringHost.entries.length;
            check(kind + " 进度随滚动连续变化", Math.abs(ringHost.scrollProgress - 1.5 / count) < 0.0001, ringHost.scrollProgress);
            const top = window.ringCenterProbe;
            ringHost.shift = 1;
            ringHost.moveTo(Qt.point(top.x, top.y - 100));
            check(kind + " 转动后上方命中编号 02", ringHost.hot === 1, ringHost.hot);
            ringHost.shift = count;
            check(kind + " 循环回起点时清空进度", ringHost.scrollProgress === 0, ringHost.scrollProgress);
            ringHost.cancel();
        }

        // 切割
        editor.command({ op: "new" });
        const box = editor.command({ op: "add", type: "rect", x: 100, y: 100, w: 200, h: 160 });
        editor.command({ op: "select", ids: [box.id] });
        const cut = editor.command({ op: "cut", x1: 200, y1: 60, x2: 200, y2: 320 });
        check("切割成两半", cut.ok && editor.itemCount === 2, editor.itemCount);

        // 编组 / 取消编组
        const ids = [];
        const all = editor.command({ op: "list" }).items || [];
        for (let i = 0; i < all.length; ++i) ids.push(all[i].id);
        editor.command({ op: "select", ids: ids });
        check("编组成功", editor.command({ op: "group" }).ok, "");
        check("取消编组成功", editor.command({ op: "ungroup" }).ok, "");

        editor.addBoard()
        check("新增独立画板", editor.boardCount===2 && editor.activeBoard===1 && editor.itemCount===0, "")
        editor.command({op:"add",type:"rect",x:-120,y:-80,w:40,h:30})
        editor.switchBoard(0)
        check("画板切换保留各自图形", editor.itemCount===2, "")
        check("四个领域",ringHost.subjects.join("/") === "常用/物理/数学/化学","")
        editor.command({op:"select",ids:ids})
        editor.command({op:"clipCopy"})
        editor.command({op:"clipPaste"})
        check("粘贴多选",editor.itemCount===4,"")
        editor.undo()
        check("撤销保留其他画板",editor.itemCount===2 && editor.boardCount===2,"")
        check("工程保存",editor.saveFile(editor.draftUrl()) && !editor.dirty(),"")
        check("工程重开",editor.openFile(editor.draftUrl()) && editor.itemCount===2 && editor.boardCount===2,"")
        editor.switchBoard(1)
        check("负坐标图形跨画板保存",editor.itemCount===1 && editor.contentBounds().x < -100 && !editor.dirty(),"")
        editor.switchBoard(0)
        const dir = editor.draftFolder() + "/";
        const formats = ["svg", "pdf", "png", "jpg"];
        for (let i = 0; i < formats.length; ++i) {
            const path = dir + "selftest." + formats[i];
            const ok = editor.command({ op: "export", path: path, scope: "content", dpi: 96 }).ok;
            check("导出 " + formats[i].toUpperCase(), ok, path);
        }

        editor.command({ op: "new" });
        return results;
    }

    function demoSelect(index) {
        const result = editor.command({ op: "list" });
        const items = result.items || [];
        if (items.length > index)
            editor.command({ op: "select", ids: [items[index].id] });
    }
    function showProjectMenu() {
        if (openPanel === "file") {
            fileMenu.close()
            return
        }
        openPanel = "file"
        fileMenu.openUnder(docPill)
    }
    function demoPanel(name) {
        if (name === "curve-menu") {
            ringHost.ringName = "library"
            ringHost.anchor = Qt.point(width * .4, height * .5)
            ringHost.openRing()
            ringHost.pickSubject("常用")
            ringHost.openCurves()
            return
        }
        if (name === "board-menu") {
            if (editor.boardCount < 2) editor.addBoard()
            editor.switchBoard(0)
            boardNavigation.openMenu()
            return
        }
        if (name === "file") {
            showProjectMenu()
            return
        }
        if (name === "object-menu") {
            Qt.callLater(() => objectMenu.openAt(Qt.point(work.x + work.width * 0.60,
                                                          work.y + work.height * 0.35)))
            return
        }
        if (name === "stroke" || name === "line-color") {
            inspectorOpen = true
            const selected=editor.command({op:"add",type:"rect",x:78,y:125,w:240,h:150,width:0.8*4/3,fill:"transparent"})
            editor.selectPart(selected.id)
            Qt.callLater(function(){
                if (name === "stroke") window.showStroke(2,stylePanel.strokeButtons)
                else lineColor.begin(Theme.artInk,1)
            })
            return
        }
        if (name === "settings" || name === "settings-export" || name === "settings-shortcuts") {
            preferences.category = name === "settings-shortcuts" ? 3 : name === "settings-export" ? 2 : 0
            preferences.open()
            return
        }
        if (name === "style" || name === "layers") { inspectorOpen=true; inspectorTab=name; stylePanel.refresh();layersPanel.refresh();return }
        window.openPanel = name;
    }
    function demoCut(x1, y1, x2, y2) {
        editor.command({ op: "cut", x1: x1, y1: y1, x2: x2, y2: y2 })
    }

    Rectangle {
        id: root
        anchors.fill: parent
        radius: 12
        color: "transparent"
        Rectangle { anchors.fill: parent; radius: 12; z: -3; color: Theme.board }
        clip: true
        border.width: 1
        border.color: "#DCD8E8"
        focus: true
        Component.onCompleted: { window.resetView(true); forceActiveFocus(); if (editor.hint.includes("草稿")) window.showHint = editor.hint }

        function inspectorEditor() {
            const input = window.activeFocusItem
            if (!input || input.cursorPosition === undefined) return null
            for (let parent = input.parent; parent; parent = parent.parent)
                if (parent === inspector) return input
            return null
        }

        function finishInspectorEdit() {
            if (inspectorEditor()) forceActiveFocus()
        }

        Keys.onPressed: function (event) {
            const k = event.key
            if (window.croppingExport) {
                if (k === Qt.Key_Escape) window.croppingExport=false
                else if (!event.isAutoRepeat && (k === Qt.Key_Return || k === Qt.Key_Enter)) cropArea.confirm()
                event.accepted=true
                return
            }
            if (preferences.visible || objectMenu.visible || fileMenu.visible || fileMenu.confirming || deletePrompt.visible || polygonPrompt.visible || boardNavigation.menuOpen || layersPanel.menuOpen || (window.activeFocusItem && window.activeFocusItem.cursorPosition !== undefined && k !== Qt.Key_Escape)) return
            const shift = event.modifiers & Qt.ShiftModifier
            const combo = rkey.shortcutCombination(k, event.modifiers)
            if (!window.boardBusy && !ringHost.curveMenu && (!ringHost.opened || ringHost.pinned)) {
                if (k === Qt.Key_Space && !event.modifiers) {
                    window.spaceDown = true
                    event.accepted = true
                    return
                }
                if (!event.isAutoRepeat && (event.modifiers & ~Qt.ShiftModifier) === 0 &&
                        [Qt.Key_Left,Qt.Key_Right,Qt.Key_Up,Qt.Key_Down].includes(k) && editor.hasSelection) {
                    const step = shift ? 10 : 1
                    editor.command({op:"nudge",dx:k===Qt.Key_Left?-step:k===Qt.Key_Right?step:0,dy:k===Qt.Key_Up?-step:k===Qt.Key_Down?step:0})
                    event.accepted = true
                    return
                }
                const command = window.actionForShortcut(combo)
                if (command && (!event.isAutoRepeat || command.repeats)) {
                    window.runShortcut(command.id)
                    event.accepted = true
                    return
                }
            }
            if (event.isAutoRepeat || (window.boardBusy && k !== Qt.Key_Escape && k !== Qt.Key_Return && k !== Qt.Key_Enter))
                return;
            // R 键由 C++ 的应用级事件过滤器转发（见 Connections rkey），此处不再处理
            if (ringHost.curveMenu) {
                if (k === Qt.Key_Escape) ringHost.dismissCurve()
                else if (k === Qt.Key_Tab || k === Qt.Key_Backtab) ringHost.cycleSubject(k === Qt.Key_Backtab || shift)
                else if (k === Qt.Key_Return || k === Qt.Key_Enter) ringHost.selectCurve(ringHost.curveIndex)
                else if (k >= Qt.Key_1 && k <= Qt.Key_4) ringHost.selectCurve(k - Qt.Key_1)
                else if ([Qt.Key_Left, Qt.Key_Up, Qt.Key_Right, Qt.Key_Down].includes(k)) {
                    const direction = k === Qt.Key_Left || k === Qt.Key_Up ? -1 : 1
                    ringHost.curveKeyboard = true
                    ringHost.curveIndex = ringHost.curveIndex < 0 ? 0 : (ringHost.curveIndex + 4 + direction) % 4
                }
                event.accepted = true
                return
            }
            if (event.key === Qt.Key_Escape) {
                if (window.floatingPanelOpen) {
                    window.openPanel = ""
                    event.accepted = true
                    return
                }
                if (ringHost.pinned) {
                    ringHost.cancel()
                    event.accepted = true
                    return
                }
                ringHost.cancel();
                boardItem.cancelPending();
                editor.clearPartSelection();
                window.currentTool = "select";
                boardItem.pendingSymbol = "";
                window.openPanel = "";
                event.accepted = true;
                return;
            }
            if (!window.boardBusy && ringHost.opened && !ringHost.pinned) {
                const command = window.actionForShortcut(combo)
                if (command && ["undo","redo","search"].includes(command.id)) {
                    window.runShortcut(command.id)
                    event.accepted = true
                    return
                }
            }
            if (ringHost.opened && !(event.modifiers & ~Qt.KeypadModifier) && event.key >= Qt.Key_1 && event.key <= Qt.Key_8) {
                ringHost.digit(event.key - Qt.Key_1);
                event.accepted = true;
                return;
            }
            if ((k === Qt.Key_Tab || k === Qt.Key_Backtab) && !(event.modifiers & ~Qt.ShiftModifier)) {
                if (ringHost.activeRing === "library") ringHost.cycleSubject(k === Qt.Key_Backtab || shift)
                else if (!window.boardBusy && !window.croppingExport && !window.openPanel &&
                         !strokePopup.visible && !lineColor.visible) boardItem.fineTune = !boardItem.fineTune
                else return
                event.accepted = true;
                return;
            }
            if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && !(event.modifiers & ~Qt.KeypadModifier)) {
                if (ringHost.pinned && ringHost.keyboardSelection && ringHost.hot >= 0) {
                    ringHost.execute(ringHost.ringName, ringHost.entries[ringHost.hot]);
                    ringHost.keyboardSelection = false;
                } else boardItem.finishPendingPath();
                event.accepted = true;
                return;
            }

        }
        Keys.onReleased: function (event) {
            if (!event.isAutoRepeat && event.key === Qt.Key_Space) window.spaceDown = false
        }

        HoverHandler {
            onPointChanged: window.cursorPos = point.position
        }
        PointHandler {
            id: drawingPointer
            target: null
            enabled: drawingBadge.name !== ""
            acceptedButtons: Qt.LeftButton
        }
        Rectangle {
            id: drawingBadge
            objectName: "drawingNameBadge"
            readonly property string name: {
                if (window.currentTool === "place") return boardItem.pendingSymbol
                const curve = ringHost.curveChoices.find(entry => entry.tool === window.currentTool)
                if (curve) return curve.name
                const tool = ringHost.commonTools.find(entry => entry.action === window.currentTool)
                return tool ? tool.label : ""
            }
            readonly property point pointer: drawingPointer.active ? drawingPointer.point.position : window.cursorPos
            visible: name !== "" && !window.croppingExport && !preferences.visible && !polygonPrompt.visible &&
                     !window.floatingPanelOpen && (!ringHost.opened || ringHost.pinned)
            x: pointer.x + width + 24 <= root.width ? pointer.x + 16 : pointer.x - width - 16
            y: pointer.y > height + 20 ? pointer.y - height - 14 : pointer.y + 48
            z: 5
            color: "#503482"
            radius: 8
            width: badgeText.implicitWidth + 18
            height: 24
            Text {
                id: badgeText
                anchors.centerIn: parent
                text: drawingBadge.name
                color: "white"
                font.family: Theme.sans
                font.pixelSize: 12
            }
        }

        Connections {
            target: rkey
            function onPointerPressed(position) {
                window.collapseOnRelease = window.inspectorOpen && !window.insideInspector(position)
            }
            function onPointerReleased() {
                // Let the target finish the click before moving the side buttons.
                if (window.collapseOnRelease) Qt.callLater(window.finishOutsideClick)
            }
            function onOutsideTextEditorPressed() { root.finishInspectorEdit() }
            function onModifierChanged(modifier, held) {
                if (modifier === Qt.ShiftModifier) boardItem.setEndpointShift(held)
                window.heldModifiers = held ? window.heldModifiers | modifier : window.heldModifiers & ~modifier
            }
            function onPressed() {
                if (preferences.visible || objectMenu.visible || fileMenu.visible || fileMenu.confirming || deletePrompt.visible || polygonPrompt.visible || boardNavigation.menuOpen || layersPanel.menuOpen || (!ringHost.pinned &&
                        (strokePopup.visible || lineColor.visible || window.openPanel || window.croppingExport))) return
                ringHost.moveTo(window.cursorPos);
                ringHost.beginPress();
            }
            function onReleased() {
                ringHost.endPress();
            }
        }

        // 顶栏拖拽区（在胶囊之下，只在空白处生效）
        MouseArea {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: 88
            onPressed: window.startSystemMove()
        }

        TraceDialog {
            id: deletePrompt
            objectName: "deletePrompt"
            property int boardIndex: -1
            property url projectFile: ""
            property string targetName: ""
            title: boardIndex < 0 ? "删除工程？" : "删除画板？"
            confirmText: "删除"
            cancellable: true
            destructive: true
            contentItem: Text {
                text: {
                    if (deletePrompt.boardIndex >= 0)
                        return "删除「" + deletePrompt.targetName + "」及其中的所有内容。" +
                               (editor.boardCount === 1 ? "工程会保留一张空白画板。" : "")
                    const path = deletePrompt.projectFile.toString()
                    return "删除「" + deletePrompt.targetName + "」及其所有画板。" +
                           (path ? "已保存的工程文件会移入系统回收站，未保存的修改会丢失。"
                                 : "当前未保存的内容将被丢弃。")
                }
                font.family: Theme.sans
                font.pixelSize: Theme.labelSize
                color: Theme.ink
                wrapMode: Text.Wrap
            }
            onAccepted: {
                if (boardIndex >= 0) editor.deleteBoard(boardIndex)
                else if (editor.deleteProject(projectFile)) fileMenu.forget(projectFile)
            }
            onClosed: root.forceActiveFocus()
        }

        // ---- 文档胶囊 ----
        DocPill {
            id: docPill
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.leftMargin: 22
            anchors.topMargin: 22
            documentName: window.documentName
            onRenameRequested: name => editor.command({op:"renameProject",name:name})
            canUndo: editor.canUndo
            canRedo: editor.canRedo
            onUndoClicked: editor.undo()
            onRedoClicked: editor.redo()
            menuOpen: window.openPanel === "file"
            onMenuClicked: window.showProjectMenu()
            onDeleteClicked: {
                window.openPanel = ""
                deletePrompt.boardIndex = -1
                deletePrompt.projectFile = editor.currentFile()
                deletePrompt.targetName = window.documentName
                deletePrompt.open()
            }
        }

        // ---- 视图与导出 ----
        ViewPill {
            id: viewPill
            anchors.right: windowButtons.left
            anchors.rightMargin: 27
            anchors.top: parent.top
            anchors.topMargin: 22
            zoomPercent: window.zoomPercent
            onZoomOutClicked: window.zoomBy(0.8)
            onZoomInClicked: window.zoomBy(1.25)
            onZoomResetClicked: window.resetView(false)
            onExportClicked: window.openPanel = (window.openPanel === "export" ? "" : "export")
        }

        WindowButtons {
            id: windowButtons
            anchors.right: parent.right
            anchors.rightMargin: 40
            anchors.top: parent.top
            anchors.topMargin: 30
            onMinimizeClicked: window.showMinimized()
            onMaximizeClicked: window.visibility === Window.Maximized
                                 ? window.showNormal() : window.showMaximized()
            onCloseClicked: window.close()
        }

        // ---- 画板 ----
        Item {
            id: work
            z: window.croppingExport ? 220 : -1
            Rectangle { anchors.fill: parent; visible: window.croppingExport; color: Theme.board }
            anchors.fill: parent

            // The rail occupies part of the horizontal space above the canvas.
            readonly property real quickBarLimit: Math.max(0, Math.min(width, quickView.x-x-12))
            function quickBarX(barWidth) {
                return Math.max(0, quickBarLimit - barWidth)
            }

            readonly property real viewScale: window.zoomPercent / 100
            readonly property point viewOrigin: Qt.point(width/2+window.panX, height/2+window.panY)
            Board {
                id: boardItem
                objectName: "drawingViewport"
                anchors.fill: parent
                viewScale: work.viewScale
                viewOrigin: work.viewOrigin
                backend: editor
                exportPreview: window.croppingExport
                tool: window.currentTool
                snapEnabled: window.snapOn
                smartGuides: prefs.guides
                snapPoints: prefs.snapPoints
                snapGrid: prefs.snapGrid
                snapPixels: prefs.snapPixels
                snapTolerance: prefs.snapTolerance
                gridStep: prefs.gridStep
                onFineTuneChanged: window.showHint = fineTune ? "分段微调模式" : "通用粗调模式"
                onGeometryPressed: window.setInspectorOpen(true)
                onObjectMenuRequested: function(localPoint) {
                    window.openPanel = ""
                    strokePopup.close()
                    objectMenu.openAt(boardItem.mapToItem(root, localPoint.x, localPoint.y))
                }
                onTextRequested: function (point) {
                    window.pendingTextPoint = point;
                    window.openPanel = "text";
                    window.currentTool = "select";
                }
                onPendingPathChanged: count => window.pathCount = count
                onDrawingFinished: window.currentTool = "select"
            }
            ExportCrop {
                id: cropArea
                board: boardItem
                z: 10
                visible: window.croppingExport
                onConfirmed: bounds => exportMenu.chooseFile(bounds)
            }

            Card {
                id: edgeQuick
                objectName: "edgeQuickBar"
                z: 4
                y: inspector.y + 5
                x: work.quickBarX(width)
                width: Math.min(568, work.quickBarLimit)
                height: 50
                visible: !window.croppingExport && !!window.partSelection.id
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 14
                    anchors.rightMargin: 16
                    spacing: 12

                    Text {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        elide: Text.ElideRight
                        text: window.partSelection.node >= 0 ? "节点 P"+String(window.partSelection.node+1).padStart(2,"0") :
                          window.partSelection.label+"  /  边 "+String(window.partSelection.edge+1).padStart(2,"0")
                        font.family: Theme.sans
                        font.pixelSize: 14; font.bold: true; color: Theme.ink
                    }
                    StrokeButtons {
                        id: quickStroke
                        Layout.preferredWidth: 220
                        Layout.preferredHeight: 38
                        visible: !!window.partSelection.style
                        active: strokePopup.visible ? strokeEditor.mode : -1
                        onPicked: part => window.showStroke(part,quickStroke)
                    }
                    Text {
                        text: window.partSelection.style ? ((window.partSelection.style.width||0)*0.75).toFixed(2)+" pt" : window.partSelection.node>=0 ?
                              Number(window.partSelection.x).toFixed(1)+" , "+Number(window.partSelection.y).toFixed(1) : ""
                        font.family: Theme.mono; font.pixelSize: 13; color: Theme.inkSoft
                    }
                    Text {
                        visible: window.rotationText !== ""
                        text: window.rotationText
                        font.family: Theme.mono; font.pixelSize: 12; color: Theme.inkSoft
                        Accessible.name: "旋转角度 " + text
                    }
                }
            }

            AttrBar {
                objectName: "selectionQuickBar"
                z: 3
                y: inspector.y + 5
                x: work.quickBarX(width)
                width: Math.min(implicitWidth, work.quickBarLimit)
                visible: !window.croppingExport && window.hasSelection && !window.partSelection.id
                selectionName: editor.selectionLabel
                objectSize: editor.selectionSize
                rotationText: window.rotationText
                property var current: { const s = editor.selectionSize; return editor.selectionInfo() }
                fixedRatio: current.count===1 && !!current.proportional
                locked: fixedRatio || boardItem.locked
                onLockClicked: boardItem.locked = !boardItem.locked
                strokeWidth: current.width === undefined ? 0 : current.width
                strokeColor: current.strokeName || "transparent"
                fillColor: current.hasFill ? current.fillName : "transparent"
                multi: editor.selectedCount > 1
                selectionCount: editor.selectedCount
                onCopyClicked: editor.command({ op:"selection.duplicate" })
                onGroupClicked: window.showHint = editor.command({ op: "group" }).ok
                                ? "已编组" : "请先选中两个以上对象"
                onStyleClicked: {
                    stylePanel.refresh();
                    window.inspectorTab = "style";
                }
            }
        }

        MouseArea {
            anchors.fill: parent
            z: -0.5
            enabled: (!ringHost.opened || ringHost.pinned) && !window.croppingExport
            property point origin
            property bool grabbing: window.spaceDown || window.currentTool === "hand"
            acceptedButtons: Qt.MiddleButton | (grabbing ? Qt.LeftButton : Qt.NoButton)
            cursorShape: pressed ? Qt.ClosedHandCursor : grabbing ? Qt.OpenHandCursor : Qt.ArrowCursor
            onPressed: mouse => { origin = Qt.point(mouse.x-window.panX, mouse.y-window.panY) }
            onPositionChanged: mouse => {
                if (pressed) { window.panX = mouse.x-origin.x; window.panY = mouse.y-origin.y }
            }
            onWheel: wheel => {
                if ((wheel.modifiers & Qt.AltModifier) &&
                        !(wheel.modifiers & (Qt.ControlModifier | Qt.MetaModifier))) {
                    // Qt on Windows reports Alt + vertical scroll on the horizontal axis.
                    const angle = wheel.angleDelta.y || wheel.angleDelta.x
                    const pixels = wheel.pixelDelta.y || wheel.pixelDelta.x
                    if (!window.boardBusy)
                        editor.rotateSelection(angle / 8 || pixels / 4)
                } else if (wheel.modifiers & Qt.ControlModifier || prefs.wheelZoom)
                    window.zoomBy(Math.pow(1.2,wheel.angleDelta.y/120),wheel.x-work.x-work.width/2,wheel.y-work.y-work.height/2)
                else if (wheel.modifiers & Qt.ShiftModifier) window.panX += wheel.angleDelta.y/2
                else {
                    window.panX += wheel.pixelDelta.x || wheel.angleDelta.x/2
                    window.panY += wheel.pixelDelta.y || wheel.angleDelta.y/2
                }
                wheel.accepted = true
            }
        }
        component SideCapsule: Card {
            default property alias buttons: stack.data
            width: 48
            height: stack.implicitHeight + 14
            radius: width / 2
            stroke: Theme.divider
            Column {
                id: stack
                anchors.centerIn: parent
                spacing: 3
            }
        }
        SideCapsule {
            id: quickView
            objectName: "canvasQuickRail"
            anchors.right: parent.right
            anchors.rightMargin: window.inspectorOpen ? inspector.width + 37 : 23
            anchors.top: inspector.top
            IconButton {
                id: inspectorToggle
                objectName: "toggleInspector"
                icon: window.inspectorOpen ? "sidebar-hide" : "sidebar-show"
                tip: window.inspectorOpen ? "收起侧栏" : "展开侧栏"
                Accessible.name: tip
                onClicked: {
                    window.setInspectorOpen(!window.inspectorOpen)
                    root.forceActiveFocus()
                }
            }
            Rectangle { width: 21; height: 1; anchors.horizontalCenter: parent.horizontalCenter; color: Theme.divider }
            IconButton {
                objectName: "fitWindow"
                icon: "fit-window"; iconSize: 21
                tip: "适应窗口 · " + window.shortcutLabel("fit")
                Accessible.name: "适应窗口"
                enabled: !window.boardBusy
                onClicked: window.fitWindow()
            }
            IconButton {
                objectName: "centerOrigin"
                icon: "canvas-origin"; iconSize: 21
                tip: "重回中心"
                Accessible.name: tip
                enabled: !window.boardBusy
                onClicked: window.centerOrigin()
            }
            Rectangle { width: 21; height: 1; anchors.horizontalCenter: parent.horizontalCenter; color: Theme.divider }
            IconButton {
                objectName: "toggleSnap"
                icon: "magnet"; selected: window.snapOn
                tip: "吸附总开关" + (selected ? " · 已开启" : " · 已关闭")
                Accessible.name: tip
                onClicked: window.snapOn = !window.snapOn
            }
            IconButton {
                objectName: "toggleGuides"
                icon: "smart-guides"; iconSize: 21; selected: prefs.guides
                tip: "智能参考线" + (selected ? " · 已开启" : " · 已关闭")
                Accessible.name: tip
                onClicked: prefs.guides = !prefs.guides
            }
        }
        SideCapsule {
            objectName: "modeRail"
            anchors.top: quickView.bottom; anchors.topMargin: 8
            anchors.horizontalCenter: quickView.horizontalCenter
            IconButton {
                objectName: "coarseMode"
                icon: "fullscreen"; tip: "通用粗调模式 · Tab"
                Accessible.name: tip
                selected: !boardItem.fineTune
                enabled: !window.boardBusy
                onClicked: { boardItem.fineTune = false; root.forceActiveFocus() }
            }
            IconButton {
                objectName: "fineMode"
                icon: "spline"; tip: "分段微调模式 · Tab"
                Accessible.name: tip
                selected: boardItem.fineTune
                enabled: !window.boardBusy
                onClicked: { boardItem.fineTune = true; root.forceActiveFocus() }
            }
        }
        Card {
            id: inspector
            objectName: "inspectorPanel"
            visible: window.inspectorOpen
            anchors.right: parent.right; anchors.rightMargin: 23
            anchors.top: parent.top; anchors.topMargin: 116
            anchors.bottom: parent.bottom; anchors.bottomMargin: 123
            width: 348; radius: 22; stroke: Theme.divider
            Row {
                x: 16; y: 14; spacing: 8
                Repeater {
                    model: ["属性","图层"]
                    delegate: Rectangle {
                        readonly property string key: index===0?"style":"layers"
                        objectName: "inspectorTab-" + key
                        width: 154; height: 34; radius: 17
                        color: window.inspectorTab===key?Theme.inkToolbar:Theme.sector
                        Text { anchors.centerIn: parent; text:modelData; font.family:Theme.sans; font.pixelSize:14; color:window.inspectorTab===parent.key?Theme.surface:Theme.ink }
                        TapHandler {
                            onTapped: {
                                if (parent.key !== "layers") layersPanel.resetInteraction()
                                window.inspectorTab=parent.key
                                layersPanel.refresh()
                                stylePanel.refresh()
                                root.forceActiveFocus()
                            }
                        }
                    }
                }
            }
            Rectangle { x:16;y:61;width:316;height:1;color:Theme.divider }
            Flickable {
                visible: window.inspectorTab==="style"
                x: 13; y: 72
                width: 322; height: inspector.height-88
                contentWidth:width
                contentHeight: stack.height
                clip:true
                Column {
                    id: stack
                    width: parent.width
                    spacing: 12
                    StylePanel {
                        id: stylePanel
                        objectName: "objectPropertiesPanel"
                        width: stack.width
                        backend: editor
                        pickerHost: root
                        part: boardItem.fineTune ? window.partSelection : ({})
                        stroke: window.strokeConfig
                        activeStrokePart: strokePopup.visible ? strokeEditor.mode : -1
                        visible: editor.hasSelection
                        onStrokeEdited: fields => window.editStroke(fields)
                        onStrokePresetRequested: part => window.showStroke(part,strokeButtons)
                        onStrokeColorRequested: lineColor.begin(Qt.color(window.strokeConfig.stroke || "#000000"),
                                                                 window.strokeConfig.opacity ?? 1)
                    }
                    Text {
                        visible: window.inspectorTab==="style" && !editor.hasSelection
                        text: "选择画板上的图形以查看属性"
                        color:Theme.inkSoft;font.family:Theme.sans;font.pixelSize:14
                    }
                }
            }
            LayersPanel {
                id: layersPanel
                objectName: "layersPanel"
                anchors.fill: parent
                anchors.topMargin: 66
                anchors.leftMargin: 13
                anchors.rightMargin: 13
                anchors.bottomMargin: 10
                backend: editor
                popupHost: root
                visible: window.inspectorTab==="layers"
                onCanvasFocusRequested: root.forceActiveFocus()
                Component.onCompleted: refresh()
            }
        }

        ColorPicker {
            id:lineColor
            parent:root
            x:inspector.x-width-10
            y:inspector.y+190
            onPreviewStarted: editor.beginPropertyAdjustment()
            onColorPreviewed: (value,opacity) => window.previewStroke({stroke:value.toString(),opacity:opacity})
            onPreviewFinished: keep => editor.finishPropertyAdjustment(keep)
            onClosed:root.forceActiveFocus()
        }
        Controls.Popup {
            id: strokePopup
            parent: root
            padding: 0
            width: 412
            height: strokeEditor.implicitHeight
            focus: true
            modal: true
            dim: false
            closePolicy: Controls.Popup.CloseOnEscape | Controls.Popup.CloseOnPressOutside
            background: Rectangle { color:"transparent" }
            contentItem: StrokeEditor {
                id: strokeEditor
                config: window.strokeConfig || ({})
                onCommit: fields => window.editStroke(fields)
                onAdjustmentStarted: editor.beginPropertyAdjustment()
                onAdjustmentPreview: fields => window.previewStroke(fields)
                onAdjustmentFinished: keep => editor.finishPropertyAdjustment(keep)
            }
            onClosed: { editor.finishPropertyAdjustment(false); root.forceActiveFocus() }
        }

        FileMenu {
            id: fileMenu
            parent: root
            backend: editor
            settings: prefs
            shortcutLabel: id => window.shortcutLabel(id)
            onSettingsRequested: preferences.open()
            onExportRequested: window.openPanel = "export"
            onClosed: if (window.openPanel === "file") window.openPanel = ""
        }

        ObjectMenu {
            id: objectMenu
            parent: root
            backend: editor
            shortcutLabel: id => window.shortcutLabel(id)
            onRequested: function(operation, option) {
                switch (operation) {
                case "layer": editor.command({op:"layer", mode:option}); break
                case "align": editor.command({op:"align", axis:option}); break
                case "flip": editor.command({op:"flip"}); break
                case "export":
                    window.openPanel = "export"
                    exportMenu.scope = "selection"
                    break
                default: window.runShortcut(operation)
                }
            }
            onClosed: root.forceActiveFocus()
        }

        // 普通卡片与 Qt Popup 一样先消费外部点击，再收起。
        MouseArea {
            id: panelDismissArea
            anchors.fill: parent
            z: 210
            visible: window.floatingPanelOpen
            acceptedButtons: Qt.AllButtons
            onClicked: window.openPanel = ""
            onWheel: wheel => wheel.accepted = true
        }

        ExportMenu {
            id: exportMenu
            z: panelDismissArea.z + 1
            settings: prefs
            onCropRequested: {
                window.openPanel = ""
                ringHost.cancel()
                window.spaceDown = false
                window.croppingExport = true
                root.forceActiveFocus()
            }
            onFeedback: message => window.showHint = message
            backend: editor
            visible: window.openPanel === "export"
            anchors.right: windowButtons.left
            anchors.rightMargin: 27
            anchors.top: parent.top
            anchors.topMargin: 86
            onClosed: {
                window.croppingExport=false
                window.openPanel=""
                root.forceActiveFocus()
            }
        }

        SearchPanel {
            id: searchPanel
            z: panelDismissArea.z + 1
            backend: editor
            visible: window.openPanel === "search"
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            anchors.topMargin: 120
            onPicked: function (name) {
                window.placeComponent(name)
                window.openPanel = ""
            }
            onClosed: window.openPanel = ""
        }

        TextPanel {
            id: textPanel
            z: panelDismissArea.z + 1
            visible: window.openPanel === "text"
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            anchors.topMargin: 210
            onSubmitted: function (text) {
                if (text.length > 0) {
                    editor.command({ op: "add", type: "text",
                                     x: window.pendingTextPoint.x, y: window.pendingTextPoint.y,
                                     text: text, font: "sans", size: 20 });
                }
                window.openPanel = "";
            }
            onCancelled: window.openPanel = ""
        }

        TraceDialog {
            id: polygonPrompt
            parent: root
            objectName: "polygonPrompt"
            title: "标准正多边形"
            cancellable: true
            confirmText: "取用"
            contentItem: Column {
                spacing: 10
                bottomPadding: 16
                Text {
                    text: "边数"
                    color: Theme.ink
                    font.family: Theme.sans
                    font.pixelSize: 14
                }
                NumberField {
                    id: polygonSides
                    objectName: "polygonSidesInput"
                    fieldLabel: "正多边形边数"
                    onScrubValue: next => value = next
                    from: 3; to: editor.maxPolygonSides; value: 5
                }
            }
            onOpened: polygonSides.forceActiveFocus()
            onAccepted: {
                boardItem.polygonSides = polygonSides.value
                window.placeComponent("标准正多边形")
            }
            onClosed: root.forceActiveFocus()
        }

        RingHost {
            holdMs: prefs.hold
            tapWindowMs: prefs.gap
            id: ringHost
            backend: editor
            objectsSelected: editor.hasSelection
            busy: window.boardBusy
            onToolPicked: function (tool) { window.currentTool = tool }
            onComponentRequested: function (symbol) {
                if (symbol === "标准正多边形") polygonPrompt.open()
                else window.placeComponent(symbol)
            }
            onObjectRequested: function (action) {
                if (action === "left" || action === "center")
                    editor.command({ op: "align", axis: action });
                else if (action === "copy")
                    editor.command({ op:"selection.duplicate" });
                else if (action === "flip")
                    editor.command({ op: "flip" });
                else if (["front","back","up","down"].includes(action))
                    editor.command({ op: "layer", mode: action });
            }
            onObjectRejected: window.showHint = "请先选中图形：Shift 点击可多选"
        }

        Rectangle {
            visible: window.showHint !== ""
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 132
            width: hintText.implicitWidth + 40
            height: 46
            radius: height/2
            color: "#F1EEF9"
            Text {
                id: hintText
                objectName: "operationToastText"
                anchors.centerIn: parent
                text: window.showHint
                font.family: Theme.sans
                font.pixelSize: 15
                font.weight: Font.DemiBold
                color: "#514A64"
            }
        }

        KeysPanel {
            id: ringDock
            z: ringHost.pinned ? ringHost.z + 1 : 0
            width: Math.min(650,root.width-496)
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 48
            activeRing: ringHost.activeRing
            onRingClicked: function(name) {
                if (window.boardBusy || window.croppingExport) return
                root.forceActiveFocus()
                ringHost.togglePinned(name, Qt.point(work.x + work.width / 2, work.y + work.height / 2))
            }
        }

        PageTag {
            id: boardNavigation
            objectName: "boardNavigation"
            anchors.left: parent.left
            anchors.leftMargin: 28
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 47
            boardCount: editor.boardCount
            activeBoard: editor.activeBoard
            onChooseBoard: index => {
                if (index !== editor.activeBoard) boardItem.finishPendingPath()
                editor.switchBoard(index)
            }
            onAddClicked: {
                boardItem.finishPendingPath()
                editor.addBoard()
            }
            onDeleteClicked: {
                window.openPanel = ""
                deletePrompt.boardIndex = editor.activeBoard
                deletePrompt.targetName = "画板 " + (editor.activeBoard + 1)
                deletePrompt.open()
            }
            onMenuClosed: root.forceActiveFocus()
        }

        Card {
            id: modifierHint
            objectName: "modifierHint"
            visible: window.showModifierHint
            anchors.right: parent.right
            anchors.rightMargin: 32
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 47
            width: Math.min(278, (root.width-ringDock.width)/2 - 44)
            height: hintRow.implicitHeight + 20
            radius: 18
            stroke: Theme.divider
            RowLayout {
                id: hintRow
                anchors.fill: parent
                anchors.margins: 10
                spacing: 8
                Rectangle {
                    Layout.preferredWidth: keyLabel.implicitWidth+14
                    Layout.preferredHeight: 24
                    radius: 7
                    color: Theme.sector
                    Text {
                        id: keyLabel
                        anchors.centerIn: parent
                        text: window.currentTool==="cut" ? "切割" : boardItem.endpointDrag ? "Shift" :
                              window.drawingHint && !window.heldModifiers ? (window.pathCount + " 点") :
                              window.altHeld && !window.ctrlHeld ? "Alt" :
                              window.ctrlHeld && window.shiftHeld ? "Ctrl + Shift" : window.ctrlHeld ? "Ctrl" : "Shift"
                        color: Theme.ink
                        font.family: Theme.mono
                        font.pixelSize: 12
                    }
                }
                Text {
                    objectName: "modifierHintText"
                    Layout.fillWidth: true
                    wrapMode: Text.WrapAnywhere
                    text: window.currentTool==="cut" ? window.drawingHint + "\nEsc 取消 · 右键退出" :
                          boardItem.endpointDrag ? (window.shiftHeld ? "方向已锁定 · 松开自由调整" : "按住锁定原方向，仅调长度") :
                          window.drawingHint && !window.heldModifiers ? window.drawingHint + "\nEnter 或右键完成 · Esc 取消" :
                          window.altHeld && !window.ctrlHeld ? (window.hasSelection ? "滚轮旋转选中图形" : "选中图形后滚轮旋转") :
                          window.ctrlHeld && window.shiftHeld && !boardItem.fineTune ? "绕中心等比缩放" :
                          window.ctrlHeld ? (boardItem.fineTune ? "滚轮缩放" : "滚轮缩放 · 绕中心拉伸") :
                          boardItem.fineTune ? "点击多选 · 方向键移动 10 px" :
                          "拖角等比 · 点击多选"
                    color: Theme.inkSoft
                    font.family: Theme.sans
                    font.pixelSize: 13
                }
            }
        }
    }

    // ---- 无边框窗口的边缘缩放命中带 ----
    component ResizeHandle: MouseArea {
        required property int edges
        readonly property bool horizontal: (edges & (Qt.LeftEdge | Qt.RightEdge)) !== 0
        readonly property bool vertical: (edges & (Qt.TopEdge | Qt.BottomEdge)) !== 0

        z: 20
        enabled: window.visibility === Window.Windowed
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton
        cursorShape: {
            if (!horizontal) return Qt.SizeVerCursor
            if (!vertical) return Qt.SizeHorCursor
            return edges === (Qt.TopEdge | Qt.LeftEdge) || edges === (Qt.BottomEdge | Qt.RightEdge)
                ? Qt.SizeFDiagCursor : Qt.SizeBDiagCursor
        }
        onPressed: mouse => { mouse.accepted = window.startSystemResize(edges) }
    }

    ResizeHandle { edges: Qt.LeftEdge; anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom; width: 6 }
    ResizeHandle { edges: Qt.RightEdge; anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom; width: 6 }
    ResizeHandle { edges: Qt.TopEdge; anchors.top: parent.top; anchors.left: parent.left; anchors.right: parent.right; height: 6 }
    ResizeHandle { edges: Qt.BottomEdge; anchors.bottom: parent.bottom; anchors.left: parent.left; anchors.right: parent.right; height: 6 }
    ResizeHandle { edges: Qt.LeftEdge | Qt.TopEdge; anchors.left: parent.left; anchors.top: parent.top; width: 12; height: 12 }
    ResizeHandle { edges: Qt.RightEdge | Qt.TopEdge; anchors.right: parent.right; anchors.top: parent.top; width: 12; height: 12 }
    ResizeHandle { edges: Qt.LeftEdge | Qt.BottomEdge; anchors.left: parent.left; anchors.bottom: parent.bottom; width: 12; height: 12 }
    ResizeHandle { edges: Qt.RightEdge | Qt.BottomEdge; anchors.right: parent.right; anchors.bottom: parent.bottom; width: 12; height: 12 }
}
