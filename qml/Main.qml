import QtQuick
import QtQuick.Window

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
    property int zoomPercent: 100
    property string currentTool: "select"
    property string activeRing: ""
    property bool snapOn: false
    property bool gridOn: true
    property bool layersOn: false
    property bool appearanceOn: false
    property bool hasSelection: editor.hasSelection
    property var pendingTextPoint: Qt.point(0, 0)
    property point cursorPos: Qt.point(800, 500)
    property bool boardBusy: false
    property string showHint: ""
    property string openPanel: ""

    onActiveChanged: if (!active) ringHost.cancel()
    onShowHintChanged: if (showHint !== "") hintTimer.restart()
    Timer {
        id: hintTimer
        interval: 2600
        onTriggered: window.showHint = ""
    }
    property string documentName: "棱镜色散研究"
    property string documentTag: "插图 03"
    property string artboardLabel: "画板 1 / 1"
    property int boardWidth: 900
    property int boardHeight: 520

    // 离屏截图与自动化测试用：直接在指针处展开某个环
    function openDemoRing(name, x, y) {
        ringHost.demoFrozen = true;
        ringHost.ringName = name;
        ringHost.objectsSelected = true;
        ringHost.cursor = Qt.point(x === undefined ? window.width * 0.42 : x,
                                   y === undefined ? window.height * 0.56 : y);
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
    function demoSelect(index) {
        const result = editor.command({ op: "list" });
        const items = result.items || [];
        if (items.length > index)
            editor.command({ op: "select", ids: [items[index].id] });
    }
    function demoPanel(name) {
        if (name === "style")
            stylePanel.refresh();
        else if (name === "layers")
            layersPanel.refresh();
        window.openPanel = name;
    }
    function demoCut(x1, y1, x2, y2) {
        const result = editor.command({ op: "cut", x1: x1, y1: y1, x2: x2, y2: y2 });
        const items = result && result.ok ? (editor.command({ op: "list" }).items || []) : [];
        const selected = items.filter(function (item) { return item.selected; });
        if (selected.length === 2)
            editor.command({ op: "update", id: selected[1].id, x: selected[1].x + 26 });
    }

    readonly property real fitScale: Math.min((root.width - 92 - 218) / boardWidth,
                                              (root.height - 76 - 132) / boardHeight,
                                              1.0)

    Rectangle {
        id: root
        anchors.fill: parent
        radius: 12
        color: Theme.workspace
        clip: true
        border.width: 1
        border.color: "#DCD8E8"
        focus: true
        Component.onCompleted: forceActiveFocus()

        Keys.onPressed: function (event) {
            if (event.isAutoRepeat)
                return;
            if (event.key === Qt.Key_R && !(event.modifiers & Qt.ShiftModifier)) {
                ringHost.moveTo(window.cursorPos);
                ringHost.beginPress();
                event.accepted = true;
                return;
            }
            if (event.key === Qt.Key_Escape) {
                ringHost.cancel();
                boardItem.cancelPending();
                window.currentTool = "select";
                boardItem.pendingSymbol = "";
                window.openPanel = "";
                event.accepted = true;
                return;
            }
            if (event.key === Qt.Key_K && (event.modifiers & Qt.ControlModifier)) {
                searchPanel.refresh("");
                window.openPanel = "search";
                event.accepted = true;
                return;
            }
            if (ringHost.opened && event.key >= Qt.Key_1 && event.key <= Qt.Key_8) {
                ringHost.digit(event.key - Qt.Key_1);
                event.accepted = true;
                return;
            }
            if (ringHost.opened && event.key === Qt.Key_Tab) {
                ringHost.cycleSubject((event.modifiers & Qt.ShiftModifier) !== 0);
                event.accepted = true;
                return;
            }
            if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                boardItem.finishPendingPath();
                event.accepted = true;
                return;
            }
            if (event.key === Qt.Key_Z && (event.modifiers & Qt.ControlModifier)) {
                if (event.modifiers & Qt.ShiftModifier)
                    editor.redo();
                else
                    editor.undo();
                event.accepted = true;
            }
        }
        Keys.onReleased: function (event) {
            if (event.isAutoRepeat)
                return;
            if (event.key === Qt.Key_R) {
                ringHost.endPress();
                event.accepted = true;
            }
        }

        HoverHandler {
            onPointChanged: window.cursorPos = point.position
        }

        DotBackground {
            anchors.fill: parent
            gridVisible: window.gridOn
        }

        // 顶栏拖拽区（在胶囊之下，只在空白处生效）
        MouseArea {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: 88
            onPressed: window.startSystemMove()
        }

        // ---- 文档胶囊 ----
        DocPill {
            id: docPill
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.leftMargin: 22
            anchors.topMargin: 22
            documentName: window.documentName
            documentTag: window.documentTag
            canUndo: editor.canUndo
            canRedo: editor.canRedo
            onUndoClicked: editor.undo()
            onRedoClicked: editor.redo()
            onMenuClicked: window.openPanel = (window.openPanel === "file" ? "" : "file")
        }

        // ---- 视图与导出 ----
        ViewPill {
            id: viewPill
            anchors.right: windowButtons.left
            anchors.rightMargin: 27
            anchors.top: parent.top
            anchors.topMargin: 22
            zoomPercent: window.zoomPercent
            onZoomOutClicked: window.zoomPercent = Math.max(60, window.zoomPercent - 10)
            onZoomInClicked: window.zoomPercent = Math.min(140, window.zoomPercent + 10)
            onZoomResetClicked: window.zoomPercent = 100
            onFitClicked: window.zoomPercent = 100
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
            anchors.fill: parent
            anchors.leftMargin: 92
            anchors.rightMargin: 218
            anchors.topMargin: 90
            anchors.bottomMargin: 144

            Item {
                id: sheet
                width: window.boardWidth
                height: window.boardHeight
                anchors.centerIn: parent
                scale: window.fitScale * window.zoomPercent / 100
                transformOrigin: Item.Center

                Rectangle {
                    anchors.fill: board
                    anchors.margins: -1
                    anchors.topMargin: 6
                    radius: 2
                    color: "#0F1430"
                    opacity: 0.10
                }
                Rectangle {
                    id: board
                    anchors.fill: parent
                    color: Theme.board

                    Board {
                        id: boardItem
                        anchors.fill: parent
                        backend: editor
                        tool: window.currentTool
                        onTextRequested: function (point) {
                            window.pendingTextPoint = point;
                            window.openPanel = "text";
                            window.currentTool = "select";
                        }
                        onPlacementRequested: function (point) {
                            if (boardItem.pendingSymbol === "")
                                return;
                            editor.command({ op: "add", type: boardItem.pendingSymbol,
                                             x: point.x, y: point.y });
                            boardItem.pendingSymbol = "";
                            window.currentTool = "select";
                        }
                    }
                }

                // 画板名与尺寸
                Row {
                    anchors.bottom: parent.top
                    anchors.bottomMargin: 10
                    anchors.left: parent.left
                    anchors.right: parent.right
                    Text {
                        text: "画板 01　/　光学示意图"
                        font.family: Theme.sans
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        color: "#4B425C"
                        opacity: 0.75
                    }
                    Item { width: parent.width - 300; height: 1 }
                    Text {
                        text: window.boardWidth + " × " + window.boardHeight + " px"
                        font.family: Theme.mono
                        font.pixelSize: 11
                        color: "#625D76"
                        opacity: 0.75
                    }
                }

                AttrBar {
                    anchors.bottom: board.top
                    anchors.bottomMargin: 32
                    anchors.right: board.right
                    visible: window.hasSelection
                    objectName: editor.selectionLabel
                    objectSize: editor.selectionSize
                    fillColor: editor.selectionFill === "无" ? Theme.artFill : editor.selectionFill
                    multi: editor.selectedCount > 1
                    selectionCount: editor.selectedCount
                    onCopyClicked: editor.command({ op: "copy", dx: 16, dy: 16 })
                    onStyleClicked: {
                        stylePanel.refresh();
                        window.openPanel = "style";
                    }
                }
            }
        }

        LeftRail {
            anchors.left: parent.left
            anchors.leftMargin: 23
            anchors.verticalCenter: parent.verticalCenter
            anchors.verticalCenterOffset: -7
            snapOn: window.snapOn
            gridOn: window.gridOn
            layersOn: window.layersOn
            appearanceOn: window.appearanceOn
            onLayersToggled: {
                window.layersOn = !window.layersOn;
                window.openPanel = window.layersOn ? "layers" : "";
                if (window.layersOn)
                    layersPanel.refresh();
            }
            onAppearanceToggled: {
                window.appearanceOn = !window.appearanceOn;
                if (window.appearanceOn) {
                    stylePanel.refresh();
                    window.openPanel = "style";
                } else {
                    window.openPanel = "";
                }
            }
            onSnapToggled: window.snapOn = !window.snapOn
            onGridToggled: window.gridOn = !window.gridOn
        }

        KeysPanel {
            id: keysPanel
            anchors.right: parent.right
            anchors.rightMargin: 44
            anchors.verticalCenter: parent.verticalCenter
            anchors.verticalCenterOffset: -7
            activeRing: ringHost.activeRing
        }

        StylePanel {
            id: stylePanel
            backend: editor
            visible: window.openPanel === "style" && editor.hasSelection
            anchors.right: keysPanel.left
            anchors.rightMargin: 16
            anchors.top: parent.top
            anchors.topMargin: 200
            onClosed: window.openPanel = ""
        }

        LayersPanel {
            id: layersPanel
            backend: editor
            visible: window.openPanel === "layers"
            anchors.left: parent.left
            anchors.leftMargin: 92
            anchors.top: parent.top
            anchors.topMargin: 120
            onClosed: window.openPanel = ""
            Component.onCompleted: refresh()
        }

        FileMenu {
            id: fileMenu
            backend: editor
            examples: editor.examples()
            visible: window.openPanel === "file"
            anchors.left: parent.left
            anchors.leftMargin: 22
            anchors.top: parent.top
            anchors.topMargin: 86
            onClosed: window.openPanel = ""
        }

        ExportMenu {
            id: exportMenu
            backend: editor
            visible: window.openPanel === "export"
            anchors.right: windowButtons.left
            anchors.rightMargin: 27
            anchors.top: parent.top
            anchors.topMargin: 86
            onClosed: window.openPanel = ""
        }

        SearchPanel {
            id: searchPanel
            backend: editor
            visible: window.openPanel === "search"
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            anchors.topMargin: 120
            onPicked: function (name) {
                boardItem.pendingSymbol = name;
                window.currentTool = "place";
                window.openPanel = "";
                window.showHint = "已取用「" + name + "」，在画板单击放置。Esc 取消。";
            }
            onClosed: window.openPanel = ""
        }

        TextPanel {
            id: textPanel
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

        RingHost {
            id: ringHost
            backend: editor
            objectsSelected: editor.hasSelection
            busy: window.boardBusy
            onToolPicked: function (tool) { window.currentTool = tool }
            onComponentRequested: function (symbol) {
                boardItem.pendingSymbol = symbol;
                window.currentTool = "place";
            }
            onObjectRequested: function (action) {
                if (action === "left" || action === "center")
                    editor.command({ op: "align", axis: action });
                else if (action === "copy")
                    editor.command({ op: "copy", dx: 16, dy: 16 });
                else if (action === "flip")
                    editor.command({ op: "flip" });
                else
                    editor.command({ op: "layer", mode: action });
            }
            onObjectRejected: window.showHint = "请先选中图形：Shift 点击可多选"
        }

        Rectangle {
            visible: window.showHint !== ""
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 132
            width: hintText.implicitWidth + 24
            height: 32
            radius: 16
            color: "#F1EEF9"
            Text {
                id: hintText
                anchors.centerIn: parent
                text: window.showHint
                font.family: Theme.sans
                font.pixelSize: 12
                color: "#514A64"
            }
        }

        ToolDock {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 48
            currentTool: window.currentTool
            onToolSelected: function (tool) { window.currentTool = tool }
        }

        PageTag {
            anchors.left: parent.left
            anchors.leftMargin: 28
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 47
            label: window.artboardLabel
        }

        HelpChip {
            anchors.right: parent.right
            anchors.rightMargin: 32
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 47
        }
    }

    // ---- 无边框窗口的边缘缩放命中带 ----
    component ResizeHandle: MouseArea {
        property int edges: 0
        onPressed: window.startSystemResize(edges)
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
