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
    property bool hasSelection: editor.hasSelection
    property var pendingTextPoint: Qt.point(0, 0)
    property string documentName: "棱镜色散研究"
    property string documentTag: "插图 03"
    property string artboardLabel: "画板 1 / 1"
    property int boardWidth: 900
    property int boardHeight: 520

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
                            window.pendingTextPoint = point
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
            onSnapToggled: window.snapOn = !window.snapOn
            onGridToggled: window.gridOn = !window.gridOn
        }

        KeysPanel {
            anchors.right: parent.right
            anchors.rightMargin: 44
            anchors.verticalCenter: parent.verticalCenter
            anchors.verticalCenterOffset: -7
            activeRing: window.activeRing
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
