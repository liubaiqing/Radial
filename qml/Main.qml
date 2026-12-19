import QtQuick
import "WorkspaceTests.js" as WorkspaceTests
import QtQuick.Window
import QtQuick.Layouts
import QtCore
import QtQuick.Controls as Controls

Window {
    id: window
    readonly property var pointerOptions: ({size:prefs.cursorSize,contrast:prefs.cursorContrast,accent:Theme.cursorAccent})
    width: 1600
    height: 1000
    minimumWidth: 1100
    minimumHeight: 720
    visible: true
    title: brand.title
    flags: Qt.Window | Qt.FramelessWindowHint
    color: "transparent"

    // ---- 界面状态（业务真相在 C++ 后端，这里只放纯界面状态）----
    property alias zoomPercent: workspace.zoomPercent
    property alias panX: workspace.panX
    property alias panY: workspace.panY
    property alias currentTool: workspace.currentTool
    property alias croppingExport: workspace.croppingExport
    property alias inspectorTab: workspace.inspectorTab
    property alias inspectorOpen: workspace.inspectorOpen
    property alias pathCount: workspace.pathCount
    readonly property QtObject commandWorkspace: workspace
    WorkspaceController {
        id: workspace
        prefsRef: prefs
        boardItemRef: boardItem
        ringHostRef: ringHost
        viewportWidth: work.width
        viewportHeight: work.height
        editingActive: window.editingActive
        modalEditing: window.arrayOpen || window.savingLocal || deleteLocal.visible
        boardBusy: window.boardBusy
        setInspectorOpen: window.setInspectorOpen
        placeComponent: window.placeComponent
    }
    function centerOrigin() { workspace.centerOrigin() }
    function fitWindow() { workspace.fitWindow() }
    function resetView(fit, explicitFit=false) { workspace.resetView(fit,explicitFit) }
    function zoomBy(factor,x=0,y=0) { workspace.zoomBy(factor,x,y) }
    function actionForShortcut(combo) { return workspace.actionForShortcut(combo) }
    function shortcutLabel(id) { return workspace.shortcutLabel(id) }
    property bool spaceDown: false
    WorkspaceSettings { id: prefs }
    readonly property string effectiveTheme: Theme.effectiveTheme
    Binding { target: Theme; property: "preference"; value: prefs.theme }
    palette.window: Theme.surface
    palette.windowText: Theme.ink
    palette.button: Theme.sector
    palette.buttonText: Theme.ink
    palette.text: Theme.ink
    palette.base: Theme.surface
    palette.highlight: Theme.accent
    palette.highlightedText: Theme.contrastInk
    palette.placeholderText: Theme.inkMuted
    palette.toolTipBase: Theme.inkToolbar
    palette.toolTipText: Theme.surface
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
        shortcutSource: workspace
        onClosed: root.forceActiveFocus()
    }
    function guardPaths(next) {
        const paths = editor.pendingPaths()
        if (!paths.length) { next(); return }
        pendingPrompt.entries = paths
        pendingPrompt.nextAction = next
        pendingPrompt.open()
    }
    onClosing: function(close) {
        if (editor.pendingPaths().length) {
            close.accepted = false
            guardPaths(() => window.close())
            return
        }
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
            localPlacement.componentName=""
            deletePrompt.close()
            objectMenu.close()
            boardItem.suspendPath()
            layersPanel.resetInteraction()
            editor.clearPartSelection()
            window.croppingExport = false
            strokePopup.close()
            window.openPanel = ""
            window.resetView(false)
            window.currentTool = "select"
        }
        function onBoardsChanged() {
            boardItem.restorePath()
            if (deletePrompt.boardIndex >= 0) deletePrompt.close()
            objectMenu.close()
            layersPanel.resetInteraction()
            strokePopup.close()
            lineColor.close()
            window.resetView(true)
        }
        function onPartPreviewChanged() { window.partSelection = editor.partInfo() }
        function onChanged() {
            window.shapePreviewActive=false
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
    property string activeRing: ""
    property alias snapOn: prefs.snap
    property bool layersOn: false
    property bool appearanceOn: false
    property bool hasSelection: editor.hasSelection
    property var pendingTextPoint: Qt.point(0, 0)
    property point cursorPos: Qt.point(800, 500)
    readonly property string localComponentName: localPlacement.componentName
    readonly property bool arrayOpen: arrayDialog.visible
    readonly property bool savingLocal: localDialog.visible
    readonly property string pathNodeOperation: nodeAction.request.op || ""
    property bool shapePreviewActive: false
    function previewShape(mode) {
        const error=boardItem.previewBoolean(mode)
        shapePreviewActive=!!mode && !error
    }
    readonly property bool editingActive: shapePreviewActive || localPlacement.visible || boardBusy || pathCount>0 || croppingExport ||
        deleteLocal.visible || localDialog.visible || arrayDialog.visible || pendingPrompt.visible || preferences.visible || fileMenu.confirming || deletePrompt.visible || polygonPrompt.visible ||
        layersPanel.deleteDialog.visible || (activeFocusItem !== null &&
        activeFocusItem.cursorPosition !== undefined && !activeFocusItem.readOnly)
    property bool boardBusy: boardItem.dragging
    property string showHint: ""
    property string openPanel: ""
    readonly property bool floatingPanelOpen: ["export", "search", "text"].includes(openPanel)
    property int heldModifiers: 0
    readonly property bool shiftHeld: (heldModifiers & Qt.ShiftModifier) !== 0
    readonly property bool ctrlHeld: (heldModifiers & Qt.ControlModifier) !== 0
    readonly property bool altHeld: (heldModifiers & Qt.AltModifier) !== 0
    readonly property string drawingHint: {
        switch (currentTool) {
        case "cutBordered":
        case "cut": return shiftHeld ? "单击增减 · 拖动追加框选"
                          : editor.hasCutTarget ? "拖动切割 · Shift 多选"
                          : "单击或框选 · Shift 多选"
        case "curve": return !pathCount ? "点击起点或拖出曲线" : pathCount % 2 ? "点击控制点" : "点击终点完成一段"
        case "cubic": return "点击落锚点，拖动调切线"
        case "spline": return "依次点击曲线经过的点"
        case "arc": return !pathCount ? "点击圆弧起点" : pathCount % 2 ? "点击弧上经过点" : "点击终点完成一段"
        case "pen": return pathCount ? "点击添加折点" : "点击起点或拖出首段"
        default: return ""
        }
    }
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
    readonly property bool editingEdge: boardItem.fineTune && !!partSelection.style
    readonly property var strokeConfig: editingEdge ? partSelection.style : objectSelection.outlineStyle
    function editStroke(fields) {
        return editingEdge ? editor.editPart(fields) : editor.editObjectStroke(fields)
    }
    function previewStroke(fields) {
        editor.previewPropertyAdjustment(editingEdge ? "part" : "outline",fields)
    }
    function placeComponent(name) {
        localPlacement.componentName=""
        boardItem.pendingSymbol = name
        currentTool = "place"
        showHint = "已取用「" + name + "」，移动查看预览，单击或拖动后松开放置。Esc 取消。"
    }
    function showStroke(part, source) {
        if (!strokeConfig) return
        const p=source.mapToItem(root,0,source.height+7)
        strokeEditor.mode=strokeEditor.bodyOnly ? 1 : part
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
        interval: 1600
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
    function testPalette(enabled) { Theme.overrides = enabled ? {selectionOutline:"#00aa11"} : {} }
    function startSelfTest() { selfTestResults = WorkspaceTests.runSelfTest(window,editor,ringHost); }
    function cancelRingProbe() { ringHost.cancel(); }
    function subChoicePoint(index) {
        const angle = (ringHost.subBoundary(index)+ringHost.subBoundary(index+1))/2
        const radius = 190 * ringHost.scaleFactor
        return Qt.point(ringCenterProbe.x+Math.sin(angle)*radius,ringCenterProbe.y-Math.cos(angle)*radius)
    }

    // 自检：覆盖三环状态机、扇区执行、转鼓、切割、编组。--selftest 时调用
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
            ringHost.openSubmenu()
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
        border.color: Theme.frameBorder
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
            contextHelp.dismiss()
            const k = event.key
            if (k===Qt.Key_Escape && (localDialog.visible || arrayDialog.visible || deleteLocal.visible)) {
                const dialog=localDialog.visible ? localDialog : arrayDialog.visible ? arrayDialog : deleteLocal
                dialog.reject()
                event.accepted=true
                return
            }
            if (localPlacement.visible && [Qt.Key_Escape,Qt.Key_Return,Qt.Key_Enter].includes(k)) {
                localPlacement.componentName=""
                event.accepted=true
                return
            }
            if (window.croppingExport) {
                if (k === Qt.Key_Escape) window.croppingExport=false
                else if (!event.isAutoRepeat && (k === Qt.Key_Return || k === Qt.Key_Enter)) cropArea.confirm()
                event.accepted=true
                return
            }
            if (deleteLocal.visible || localDialog.visible || arrayDialog.visible || pendingPrompt.visible || preferences.visible || objectMenu.visible || fileMenu.visible || fileMenu.confirming || deletePrompt.visible || polygonPrompt.visible || boardNavigation.menuOpen || layersPanel.menuOpen || (window.activeFocusItem && window.activeFocusItem.cursorPosition !== undefined && k !== Qt.Key_Escape)) return
            const shift = event.modifiers & Qt.ShiftModifier
            if (boardItem.dragging && !ringHost.opened && !window.floatingPanelOpen &&
                !(event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier)) &&
                boardItem.precisionKey(k,!!shift || k===Qt.Key_Backtab)) {
                event.accepted=true
                return
            }
            const combo = rkey.shortcutCombination(k, event.modifiers)
            if (!window.boardBusy && !ringHost.subMenu && (!ringHost.opened || ringHost.pinned)) {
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
            if (ringHost.subMenu) {
                if (k === Qt.Key_Escape) ringHost.dismissSubmenu()
                else if (k === Qt.Key_Tab || k === Qt.Key_Backtab) ringHost.cycleSubject(k === Qt.Key_Backtab || shift)
                else if (k === Qt.Key_Return || k === Qt.Key_Enter) ringHost.selectSubtool(ringHost.subIndex)
                else if (k >= Qt.Key_1 && k < Qt.Key_1 + ringHost.subChoices.length) ringHost.selectSubtool(k - Qt.Key_1)
                else if ([Qt.Key_Left, Qt.Key_Up, Qt.Key_Right, Qt.Key_Down].includes(k)) {
                    const direction = k === Qt.Key_Left || k === Qt.Key_Up ? -1 : 1
                    ringHost.subKeyboard = true
                    ringHost.subIndex = ringHost.subIndex < 0 ? 0 : (ringHost.subIndex + ringHost.subChoices.length + direction) % ringHost.subChoices.length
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
            if (k===Qt.Key_F6 && stylePanel.visible && !event.modifiers) {
                stylePanel.focusFirstAction()
                event.accepted=true
                return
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
            readonly property var values: boardItem.measurements
            readonly property bool editing: values.some(v => v.active)
            readonly property bool reading: values.length > 0 && (prefs.liveParameters || editing)
            readonly property string name: {
                if (reading && window.currentTool==="select") return "移动"
                if (reading && (window.currentTool==="cut" || window.currentTool==="cutBordered")) return "切割"
                if (reading && window.currentTool==="rect") return "矩形"
                if (window.currentTool === "place") return boardItem.pendingSymbol
                const curve = ringHost.curveChoices.find(entry => entry.tool === window.currentTool)
                if (curve) return curve.name
                const tool = ringHost.commonTools.find(entry => entry.action === window.currentTool)
                return tool ? tool.label : ""
            }
            readonly property point pointer: drawingPointer.active ? drawingPointer.point.position : window.cursorPos
            visible: name !== "" && !window.croppingExport && !preferences.visible && !polygonPrompt.visible &&
                     !window.floatingPanelOpen && (!ringHost.opened || ringHost.pinned)
            readonly property real limit: window.inspectorOpen ? quickView.x - 6 : root.width - 6
            x: Math.max(6, Math.min(limit-width, pointer.x + width + 20 <= limit ? pointer.x + 16 : pointer.x - width - 16))
            y: pointer.y > height + 20 ? pointer.y - height - 14 : pointer.y + 48
            z: 5
            color: Theme.guideBadge
            radius: 8
            width: readings.implicitWidth + 18
            height: reading ? 30 : 24
            Row {
                id: readings
                anchors.centerIn: parent
                spacing: 6
                Text {
                id: badgeText
                anchors.verticalCenter: parent.verticalCenter
                    text: drawingBadge.name
                    color: Theme.toolBadgeText
                    font.family: Theme.sans
                    font.pixelSize: 12
                }
                Repeater {
                    model: drawingBadge.reading ? drawingBadge.values : []
                    Rectangle {
                        required property var modelData
                        width: valueText.implicitWidth + 10
                        height: 22
                        radius: 5
                        color: modelData.active ? "white" : modelData.locked ? "#C8F2DC" : "transparent"
                        Text {
                            id: valueText
                            anchors.centerIn: parent
                            text: (modelData.locked ? "✓ " : "") + modelData.text
                            color: modelData.active || modelData.locked ? "#292142" : Theme.toolBadgeText
                            font.pixelSize: 12
                        }
                    }
                }
            }
        }

        Connections {
            target: rkey
            function onPointerPressed(position) {
                contextHelp.dismiss()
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
                if (deleteLocal.visible || localDialog.visible || arrayDialog.visible || pendingPrompt.visible || preferences.visible || objectMenu.visible || fileMenu.visible || fileMenu.confirming || deletePrompt.visible || polygonPrompt.visible || boardNavigation.menuOpen || layersPanel.menuOpen || (!ringHost.pinned &&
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
            id: pendingPrompt
            objectName: "pendingPathsDialog"
            property var entries: []
            property var nextAction
            title: "存在未完成的绘制"
            cancellable: true
            cancelText: "返回编辑"
            alternateText: "放弃未完成"
            confirmText: "完成绘制"
            contentItem: ListView {
                implicitHeight: Math.min(260, contentHeight+16)
                clip: true
                model: pendingPrompt.entries
                delegate: Text {
                    required property string modelData
                    text: modelData
                    height: 32
                    color: Theme.ink
                    font.family: Theme.sans
                    font.pixelSize: Theme.labelSize
                }
            }
            onAccepted: if (editor.resolvePaths(true)) Qt.callLater(nextAction)
            onAlternateRequested: {
                close()
                editor.resolvePaths(false)
                Qt.callLater(nextAction)
            }
            onClosed: root.forceActiveFocus()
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
                               (editor.pendingOnBoard(deletePrompt.boardIndex) ? "未完成的路径也会丢失。" : "") +
                               (editor.boardCount === 1 ? "工程会保留一张空白画板。" : "")
                    const path = deletePrompt.projectFile.toString()
                    return "删除「" + deletePrompt.targetName + "」及其所有画板。" +
                           (editor.pendingPaths().length ? "未完成的路径也会丢失。" : "") +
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
            MouseArea {
                id: localPlacement
                objectName: "localPlacement"
                function refreshPreview() {
                    boardItem.previewLocal(componentName,boardItem.toScene(Qt.point(mouseX,mouseY)))
                }
                onComponentNameChanged: refreshPreview()
                onPositionChanged: if (componentName) refreshPreview()
                Connections {
                    target: boardItem
                    enabled: !!localPlacement.componentName
                    function onViewChanged() { localPlacement.refreshPreview() }
                }
                property string componentName: ""
                anchors.fill: parent
                visible: componentName!==""
                z: 2
                hoverEnabled: true
                cursorShape: Qt.CrossCursor
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                onClicked: mouse => {
                    if(mouse.button===Qt.RightButton) { componentName=""; return }
                    const pos=boardItem.toScene(Qt.point(mouse.x,mouse.y))
                    const result=editor.command({op:"library",action:"place",name:componentName,x:pos.x,y:pos.y})
                    if(result.ok) componentName=""
                }
                Rectangle {
                    x:Math.max(0,Math.min(parent.width-width,parent.mouseX+16))
                    y:Math.max(0,Math.min(parent.height-height,parent.mouseY+18))
                    width:Math.min(300,localLabel.implicitWidth+20); height:30
                    radius:12;color:Theme.inkToolbar
                    Text {
                        id:localLabel;anchors.centerIn:parent;width:parent.width-16
                        font.family:Theme.sans;color:Theme.surface;elide:Text.ElideRight
                        text:localPlacement.componentName+" · 点击放置"
                    }
                }
            }
            Board {
                id: boardItem
                objectName: "drawingViewport"
                anchors.fill: parent
                viewScale: work.viewScale
                viewOrigin: work.viewOrigin
                backend: editor
                exportPreview: window.croppingExport
                overlayColors: Theme.overlay
                cursorOptions: ({size:prefs.cursorSize,follow:prefs.cursorFollow,badges:prefs.cursorBadges,
                                 markers:prefs.snapMarkers,contrast:prefs.cursorContrast,
                                 accent:window.pointerOptions.accent,shift:window.shiftHeld})
                tool: window.currentTool
                snapEnabled: window.snapOn
                smartGuides: prefs.guides
                snapPoints: prefs.snapPoints
                showGrid: prefs.showGrid
                snapGrid: prefs.snapGrid
                snapPixels: prefs.snapPixels
                snapTolerance: prefs.snapTolerance
                gridStep: prefs.gridStep
                onFineTuneChanged: { editor.workspaceChanged(); window.showHint = fineTune ? "分段微调模式" : "通用粗调模式" }
                onGeometryPressed: window.setInspectorOpen(true)
                onObjectMenuRequested: function(localPoint,blank) {
                    window.openPanel = ""
                    strokePopup.close()
                    const origin=boardItem.viewOrigin
                    objectMenu.openAt(boardItem.mapToItem(root, localPoint.x, localPoint.y),blank,
                        [(localPoint.x-origin.x)/boardItem.viewScale,(localPoint.y-origin.y)/boardItem.viewScale])
                }
                onTextRequested: function (point) {
                    window.pendingTextPoint = point;
                    window.openPanel = "text";
                    window.currentTool = "select";
                }
                onResumeTool: toolName => window.currentTool = toolName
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
                        bodyOnly: !!window.partSelection.closedContour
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
            cursorShape: pressed ? Qt.ClosedHandCursor : grabbing ? Qt.OpenHandCursor : undefined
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
            IconButton {
                objectName: "toggleGrid"
                icon: "grid-2x2"; iconSize: 20; selected: prefs.showGrid
                tip: "显示网格" + (selected ? " · 已开启" : " · 已关闭")
                Accessible.name: tip
                onClicked: prefs.showGrid = !prefs.showGrid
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
            width: Math.round(Math.min(parent.width*0.345, 348*Theme.textScale)); radius: 22; stroke: Theme.divider
            Row {
                x: 16; y: 14; spacing: 8
                Repeater {
                    model: ["属性","图层"]
                    delegate: Rectangle {
                        readonly property string key: index===0?"style":"layers"
                        objectName: "inspectorTab-" + key
                        width: (inspector.width-40)/2; height: 34; radius: 17
                        color: window.inspectorTab===key?Theme.inkToolbar:Theme.sector
                        Text { anchors.centerIn: parent; text:modelData; font.family:Theme.sans; font.pixelSize:Math.round(14*Theme.textScale); color:window.inspectorTab===parent.key?Theme.surface:Theme.ink }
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
            Rectangle { x:16;y:61;width:parent.width-32;height:1;color:Theme.divider }
            Flickable {
                visible: window.inspectorTab==="style"
                x: 13; y: 72
                id: propertyScroll
                width: inspector.width-26; height: inspector.height-88
                contentWidth:width
                contentHeight: stack.height
                clip:true
                Column {
                    id: stack
                    width: parent.width
                    spacing: 12
                    StylePanel {
                        onRevealGroup: groupId=>{
                            window.inspectorTab="layers"
                            layersPanel.revealGroup(groupId)
                        }
                        onRepeatRequested: arrayDialog.open()
                        onWholeRequested: { boardItem.fineTune=false; editor.clearPartSelection() }
                        onOperationPreview: mode=>window.previewShape(mode)
                        id: stylePanel
                        onRevealAction: item=>{
                            const top=item.mapToItem(stack,0,0).y
                            if (top<propertyScroll.contentY) propertyScroll.contentY=top
                            else if (top+item.height>propertyScroll.contentY+propertyScroll.height)
                                propertyScroll.contentY=top+item.height-propertyScroll.height
                        }
                        objectName: "objectPropertiesPanel"
                        width: stack.width
                        backend: editor
                        pickerHost: root
                        part: boardItem.fineTune ? window.partSelection : ({})
                        stroke: window.strokeConfig
                        activeStrokePart: strokePopup.visible ? strokeEditor.mode : -1
                        visible: editor.hasSelection && !window.objectSelection.readOnly
                        onStrokeEdited: fields => window.editStroke(fields)
                        onStrokePresetRequested: part => window.showStroke(part,strokeButtons)
                        onStrokeColorRequested: lineColor.begin(Qt.color(window.strokeConfig.stroke || "#000000"),
                                                                 window.strokeConfig.opacity ?? 1)
                    }
                    Column {
                        width:stack.width
                        spacing:14
                        readonly property bool locked: !!window.objectSelection.readOnly
                        visible: locked || !editor.hasSelection
                        Text {
                            width:parent.width
                            color:Theme.ink; font.family:Theme.sans; font.pixelSize:16; font.weight:Font.DemiBold
                            text: parent.locked ? "已锁定 · 只读" : "画板 " + (editor.activeBoard+1)
                        }
                        Text {
                            width:parent.width; wrapMode:Text.WrapAnywhere
                            color:Theme.inkSoft; font.family:Theme.sans; font.pixelSize:14
                            text: parent.locked ? "选区包含锁定图层，解锁后可编辑。\n"+(window.objectSelection.lockedNames || []).join("、")
                                                : "无限画布   ·   单位 px   ·   缩放 "+Math.round(window.zoomPercent)+"%"
                        }
                        Row {
                            spacing:10
                            Repeater {
                                model: parent.parent.locked ? (window.objectSelection.lockOwner ? ["解锁 "+window.objectSelection.lockLabel,"查看图层"] : ["查看图层"]) : ["适应窗口","重回中心"]
                                Rectangle {
                                    width:150; height:36; radius:12; color:Theme.sector
                                    objectName: "summaryAction-"+index
                                    Text { anchors.centerIn:parent; width:130; horizontalAlignment:Text.AlignHCenter; elide:Text.ElideRight
                                        text:modelData; font.family:Theme.sans; font.pixelSize:14; color:Theme.ink }
                                    TapHandler { onTapped:{
                                        if (!window.objectSelection.readOnly) {
                                            if (index===0) window.fitWindow()
                                            else window.centerOrigin()
                                        } else if (index===0 && window.objectSelection.lockOwner)
                                            editor.setLayerFlag(window.objectSelection.lockOwner,"locked",false)
                                        else { window.inspectorTab="layers"; layersPanel.refresh() }
                                    } }
                                }
                            }
                        }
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
            onColorPreviewed: (value,opacity,fields) => window.previewStroke(fields)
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
                bodyOnly: window.editingEdge ? !!window.partSelection.closedContour : !!window.objectSelection.closedContour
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
            guardPaths: window.guardPaths
            parent: root
            backend: editor
            settings: prefs
            shortcutLabel: id => window.shortcutLabel(id)
            onSettingsRequested: preferences.open()
            onExportRequested: window.openPanel = "export"
            onClosed: if (window.openPanel === "file") window.openPanel = ""
        }

        TraceDialog {
            id: localDialog
            objectName: "saveLocalDialog"
            title: "保存到我的元件"
            confirmText: "保存"
            cancellable: true
            onOpened: localName.forceActiveFocus()
            onAccepted: {
                const r=editor.command({op:"library",action:"save",name:localName.text})
                if (r.ok) window.showHint="已保存 · 元件环「我的」可跨工程取用"
                else Qt.callLater(()=>localDialog.open())
            }
            contentItem: Controls.TextField {
                id: localName
                objectName: "localComponentName"
                placeholderText: "输入元件名称"
                maximumLength: 80
                color: Theme.ink
                font.family: Theme.sans
                background: Rectangle {color:Theme.sector;radius:8;border.color:Theme.divider}
                onAccepted: localDialog.accept()
            }
        }
        TraceDialog {
            id: deleteLocal
            property string entry: ""
            title: "从本机元件库删除？"
            cancellable: true
            destructive: true
            confirmText: "删除"
            contentItem: Text {
                text: "删除「"+deleteLocal.entry+"」后，已放置的图形仍会保留。"
                textFormat: Text.PlainText
                color: Theme.ink; font.family: Theme.sans; wrapMode: Text.WrapAnywhere
            }
            onAccepted: {
                if (editor.command({op:"library",action:"delete",name:entry,confirm:true}).ok)
                    window.showHint="已从本机元件库删除"
            }
        }
        ArrayDialog { id: arrayDialog; backend: editor; board: boardItem }
        ObjectMenu {
            id: objectMenu
            canBoolean: !!window.objectSelection.canBoolean
            canAlign: !!window.objectSelection.canAlign
            canDistribute: !!window.objectSelection.canDistribute
            useLast: editor.alignLast && canAlign && !!window.objectSelection.anchorId
            canGroup: !!window.objectSelection.canGroup
            canUngroup: !!window.objectSelection.canUngroup
            canDivide: !!window.objectSelection.canDivide
            part: boardItem.fineTune ? window.partSelection : ({})
            onPreviewBoolean: mode=>window.previewShape(mode)
            parent: root
            backend: editor
            shortcutLabel: id => window.shortcutLabel(id)
            onRequested: function(operation, option) {
                switch (operation) {
                case "layer": editor.command({op:"layer", mode:option}); break
                case "saveLocal": localName.clear(); localDialog.open(); break
                case "whole": boardItem.fineTune=false; editor.clearPartSelection(); break
                case "inspect": window.inspectorTab="style"; window.setInspectorOpen(true); break
                case "resetCenter": window.centerOrigin(); break
                case "array": arrayDialog.open(); break
                case "boolean": editor.command({op:"boolean",mode:option}); break
                case "align": editor.command({op:"align", axis:option}); break
                case "flip": editor.command({op:"flip",axis:option || "horizontal"}); break
                case "export":
                    window.openPanel = "export"
                    exportMenu.scope = "selection"
                    break
                default: window.runShortcut(operation)
                }
            }
            onClosed: if (!arrayDialog.visible && !localDialog.visible) root.forceActiveFocus()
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
            alignIssue: window.objectSelection.alignIssue || ""
            busy: window.boardBusy
            onToolPicked: function (tool) { localPlacement.componentName=""; window.currentTool = tool }
            onLocalRequested: function(name) {
                window.currentTool="select"
                localPlacement.componentName=name
                root.forceActiveFocus()
            }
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
            onChooseBoard: index => editor.switchBoard(index)
            onAddClicked: editor.addBoard()
            onDeleteClicked: {
                window.openPanel = ""
                deletePrompt.boardIndex = editor.activeBoard
                deletePrompt.targetName = "画板 " + (editor.activeBoard + 1)
                deletePrompt.open()
            }
            onMenuClosed: root.forceActiveFocus()
        }

        Rectangle {
            id: nodeAction
            objectName: "pathNodeAction"
            readonly property var part: window.partSelection
            readonly property var request: boardItem.fineTune && part.node>=0 && !boardItem.dragging &&
                    window.currentTool==="select" && !window.croppingExport && !ringHost.opened
                    ? editor.selectedPathAction() : ({})
            visible: !!request.op
            z: 11
            width: actionLabel.implicitWidth+24
            height: 30
            radius: 15
            color: Theme.inkToolbar
            x: Math.max(4,Math.min(parent.width-width-4,work.viewOrigin.x+(part.x||0)*work.viewScale+14))
            y: Math.max(4,Math.min(parent.height-height-4,work.viewOrigin.y+(part.y||0)*work.viewScale-40))
            Text {
                id: actionLabel
                anchors.centerIn: parent
                text: parent.request.op==="path.open" ? "断开" : "连接"
                color: Theme.surface
                font.family: Theme.sans
                font.pixelSize: 13
            }
            MouseArea {
                anchors.fill: parent
                onClicked: editor.command(parent.request)
            }
        }
        Rectangle {
            visible: !!localPlacement.componentName
            anchors.horizontalCenter: parent.horizontalCenter
            y: 92
            radius: 18
            height: 38
            width: localActions.implicitWidth+28
            z: 12
            color: Theme.surface
            border.color: Theme.divider
            Row {
                id: localActions
                anchors.centerIn: parent
                spacing: 14
                Text {
                    text: "我的元件 · "+localPlacement.componentName
                    textFormat: Text.PlainText
                    width: Math.min(implicitWidth,230); elide: Text.ElideRight
                    anchors.verticalCenter: parent.verticalCenter
                    color: Theme.ink; font.family: Theme.sans
                }
                IconButton {
                    objectName: "deleteLocalComponent"
                    icon: "trash"; iconColor: Theme.danger; tip: "从本机元件库删除"
                    onClicked: {
                        deleteLocal.entry=localPlacement.componentName
                        localPlacement.componentName=""
                        deleteLocal.open()
                    }
                }
            }
        }
        ContextHint {
            id: contextHelp
            app: window
            board: boardItem
            document: editor
            settingsSource: prefs
            ring: ringHost
            dock: ringDock
            layers: layersPanel
            crop: cropArea
            exportPage: exportMenu
            settingsPage: preferences
            numericEditing: drawingBadge.editing
            boardMenu: boardNavigation.menuOpen
            colorOpen: lineColor.visible || stylePanel.colorPopup.visible
            strokeOpen: strokePopup.visible
            menuOpen: objectMenu.visible || fileMenu.visible || layersPanel.menuOpen
            searchEmpty: searchPanel.results.length===0
            fileDialog: fileMenu.nativeDialogOpen || preferences.nativeDialogOpen || exportMenu.nativeDialogOpen
            confirmation: deleteLocal.visible || localDialog.visible || arrayDialog.visible || pendingPrompt.visible || fileMenu.confirming || deletePrompt.visible ||
                          polygonPrompt.visible || layersPanel.deleteDialog.visible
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
