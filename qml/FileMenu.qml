import QtQuick
import QtQuick.Layouts
import QtQuick.Dialogs

// 文档胶囊的汉堡菜单
Card {
    id: root
    width: 260
    height: menu.implicitHeight + 24
    radius: 16
    stroke: "#DCD8E7"
    elevation: 1.4

    property QtObject backend
    property var examples: []
    signal closed()

    function item(text, action) { return { text: text, action: action }; }

    ColumnLayout {
        id: menu
        anchors.fill: parent
        anchors.margins: 12
        spacing: 2

        Repeater {
            model: [
                { text: "新建画板", action: "new" },
                { text: "打开工程…", action: "open" },
                { text: "保存工程…", action: "save" },
                { text: "另存为…", action: "saveas" }
            ]
            delegate: Rectangle {
                Layout.fillWidth: true
                implicitHeight: 32
                radius: 8
                color: rowHover.hovered ? "#F2EFF9" : "transparent"
                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    text: modelData.text
                    font.family: Theme.sans
                    font.pixelSize: 13
                    color: "#3D3554"
                }
                HoverHandler { id: rowHover; cursorShape: Qt.PointingHandCursor }
                TapHandler {
                    onTapped: {
                        if (modelData.action === "new") backend.newDocument();
                        else if (modelData.action === "open") openDialog.open();
                        else if (modelData.action === "save") saveDialog.open();
                        else if (modelData.action === "saveas") saveAsDialog.open();
                        root.closed();
                    }
                }
            }
        }

        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.divider; Layout.topMargin: 4; Layout.bottomMargin: 4 }

        Text {
            text: "示例"
            font.family: Theme.sans
            font.pixelSize: 11
            color: "#8E86A3"
            Layout.leftMargin: 10
        }
        Repeater {
            model: root.examples
            delegate: Rectangle {
                Layout.fillWidth: true
                implicitHeight: 30
                radius: 8
                color: exHover.hovered ? "#F2EFF9" : "transparent"
                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    text: modelData
                    font.family: Theme.sans
                    font.pixelSize: 12
                    color: "#4A4258"
                }
                HoverHandler { id: exHover; cursorShape: Qt.PointingHandCursor }
                TapHandler {
                    onTapped: { backend.openExample(modelData); root.closed(); }
                }
            }
        }
    }

    FileDialog {
        id: openDialog
        title: "打开工程"
        nameFilters: ["迹线工程 (*.trace)", "旧版工程 (*.sci)"]
        onAccepted: backend.openFile(selectedFile)
    }
    FileDialog {
        id: saveDialog
        title: "保存工程"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "trace"
        nameFilters: ["迹线工程 (*.trace)"]
        onAccepted: backend.saveFile(selectedFile)
    }
    FileDialog {
        id: saveAsDialog
        title: "另存为"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "trace"
        nameFilters: ["迹线工程 (*.trace)"]
        onAccepted: backend.saveFile(selectedFile)
    }
}
