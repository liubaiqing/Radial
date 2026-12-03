import QtQuick
import QtQuick.Layouts
import QtQuick.Dialogs

// 导出下拉：格式 · 范围 · 位图 DPI
Card {
    id: root
    width: 268
    height: content.implicitHeight + 24
    radius: 16
    stroke: "#DCD8E7"
    elevation: 1.4

    property QtObject backend
    property string format: "svg"
    property string scope: "all"
    property int dpi: 192
    signal closed()

    function suffix() { return format === "jpg" ? "jpg" : format; }

    ColumnLayout {
        id: content
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8

        Text { text: "格式"; font.family: Theme.sans; font.pixelSize: 11; color: "#8E86A3" }
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            Repeater {
                model: [["SVG", "svg"], ["PDF", "pdf"], ["PNG", "png"], ["JPG", "jpg"]]
                delegate: Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 30
                    radius: 15
                    color: root.format === modelData[1] ? "#392A58"
                           : (fmtHover.hovered ? "#F2EFF9" : "transparent")
                    border.width: root.format === modelData[1] ? 0 : 1
                    border.color: "#DDDAEC"
                    Text {
                        anchors.centerIn: parent
                        text: modelData[0]
                        font.family: Theme.sans
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                        color: root.format === modelData[1] ? "#FFFFFF" : "#514A64"
                    }
                    HoverHandler { id: fmtHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: root.format = modelData[1] }
                }
            }
        }

        Text { text: "范围"; font.family: Theme.sans; font.pixelSize: 11; color: "#8E86A3" }
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            Repeater {
                model: [["全部", "all"], ["选区", "selection"], ["内容", "content"]]
                delegate: Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 30
                    radius: 15
                    color: root.scope === modelData[1] ? "#392A58"
                           : (scopeHover.hovered ? "#F2EFF9" : "transparent")
                    border.width: root.scope === modelData[1] ? 0 : 1
                    border.color: "#DDDAEC"
                    Text {
                        anchors.centerIn: parent
                        text: modelData[0]
                        font.family: Theme.sans
                        font.pixelSize: 12
                        color: root.scope === modelData[1] ? "#FFFFFF" : "#514A64"
                    }
                    HoverHandler { id: scopeHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: root.scope = modelData[1] }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            visible: root.format === "png" || root.format === "jpg"
            Text { text: "DPI"; font.family: Theme.sans; font.pixelSize: 11; color: "#8E86A3" }
            Repeater {
                model: [96, 192, 300]
                delegate: Rectangle {
                    implicitWidth: 50
                    implicitHeight: 26
                    radius: 13
                    color: root.dpi === modelData ? "#ECE6F6" : "transparent"
                    border.width: 1
                    border.color: "#DDDAEC"
                    Text { anchors.centerIn: parent; text: modelData; font.family: Theme.mono; font.pixelSize: 11; color: "#514A64" }
                    TapHandler { onTapped: root.dpi = modelData }
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                }
            }
            Item { Layout.fillWidth: true }
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 34
            radius: 17
            color: Theme.ink
            Text { anchors.centerIn: parent; text: "选择位置并导出"; font.family: Theme.sans; font.pixelSize: 13; font.weight: Font.DemiBold; color: "#FFFFFF" }
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: saveDialog.open() }
        }
    }

    FileDialog {
        id: saveDialog
        fileMode: FileDialog.SaveFile
        defaultSuffix: root.suffix()
        nameFilters: ["导出文件 (*." + root.suffix() + ")"]
        onAccepted: {
            backend.exportFile(selectedFile, root.scope, root.dpi);
            root.closed();
        }
    }
}
