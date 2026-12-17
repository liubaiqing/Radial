import QtQuick
import QtQuick.Layouts
import QtQuick.Dialogs

// 导出下拉：格式 · 范围 · 位图 DPI
Card {
    id: root
    readonly property bool nativeDialogOpen: saveDialog.visible
    objectName: "exportOptions"
    width: 268
    height: content.implicitHeight + 24
    radius: 16
    stroke: Theme.menuBorder
    elevation: 1.4

    property QtObject backend
    property QtObject settings
    property string format: SettingsSchema.defaults.exportFormat
    property string scope: "content"
    property bool transparentBackground: false
    property rect exportCrop: Qt.rect(0,0,0,0)
    signal cropRequested()
    function chooseFile(rect) {
        exportCrop = rect
        const destination = backend.exportDestination(settings.exportFolder, settings.exportNaming, suffix())
        saveDialog.currentFolder = destination.folder
        saveDialog.selectedFile = destination.file
        saveDialog.open()
    }
    onVisibleChanged: {
        if (!visible || !settings) return
        format = settings.exportFormat
        dpi = settings.exportDpi
        scope = "content"
        transparentBackground = format !== "jpg" && settings.exportTransparent
    }
    property int dpi: SettingsSchema.defaults.exportDpi
    signal closed()
    signal feedback(string message)

    function suffix() { return format === "jpg" ? "jpg" : format; }

    ColumnLayout {
        id: content
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8

        Text { text: "格式"; font.family: Theme.sans; font.pixelSize: 11; color: Theme.secondaryMuted }
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            Repeater {
                model: SettingsSchema.choices.exportFormat.map(f=>[f.toUpperCase(),f])
                delegate: Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 30
                    radius: 15
                    color: root.format === modelData[1] ? Theme.ringTab
                           : (fmtHover.hovered ? Theme.sector : "transparent")
                    border.width: root.format === modelData[1] ? 0 : 1
                    border.color: Theme.divider
                    Text {
                        anchors.centerIn: parent
                        text: modelData[0]
                        font.family: Theme.sans
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                        color: root.format === modelData[1] ? Theme.contrastInk : Theme.labelSoft
                    }
                    HoverHandler { id: fmtHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: {
                        root.format = modelData[1]
                        if (root.format === "jpg") root.transparentBackground = false
                    } }
                }
            }
        }

        Text { text: "范围"; font.family: Theme.sans; font.pixelSize: 11; color: Theme.secondaryMuted }
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            Repeater {
                model: [["自动裁切", "content"], ["框选范围", "crop"], ["选中图形", "selection"]]
                delegate: Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 30
                    radius: 15
                    color: root.scope === modelData[1] ? Theme.ringTab
                           : (scopeHover.hovered ? Theme.sector : "transparent")
                    border.width: root.scope === modelData[1] ? 0 : 1
                    border.color: Theme.divider
                    Text {
                        anchors.centerIn: parent
                        text: modelData[0]
                        font.family: Theme.sans
                        font.pixelSize: 12
                        color: root.scope === modelData[1] ? Theme.contrastInk : Theme.labelSoft
                    }
                    HoverHandler { id: scopeHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: {
                        root.scope = modelData[1]
                        if (root.scope === "selection") {
                            root.transparentBackground = true
                            if (root.format === "jpg") root.format = "png"
                        }
                    } }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            visible: root.format === "png" || root.format === "jpg"
            Text { text: "DPI"; font.family: Theme.sans; font.pixelSize: 11; color: Theme.secondaryMuted }
            Repeater {
                model: SettingsSchema.choices.exportDpi
                delegate: Rectangle {
                    implicitWidth: 50
                    implicitHeight: 26
                    radius: 13
                    color: root.dpi === modelData ? Theme.exportSelected : "transparent"
                    border.width: 1
                    border.color: Theme.divider
                    Text { anchors.centerIn: parent; text: modelData; font.family: Theme.mono; font.pixelSize: 11; color: Theme.labelSoft }
                    TapHandler { onTapped: root.dpi = modelData }
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                }
            }
            Item { Layout.fillWidth: true }
        }

        PreferenceSwitch {
            Layout.fillWidth: true
            text: "透明背景"
            checked: root.transparentBackground
            enabled: root.format !== "jpg"
            onToggled: root.transparentBackground = checked
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 34
            radius: 17
            color: Theme.ink
            Text { anchors.centerIn: parent; text: root.scope === "crop" ? "在画布上框选" : "选择位置并导出"; font.family: Theme.sans; font.pixelSize: 13; font.weight: Font.DemiBold; color: Theme.contrastInk }
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: {
                if (root.scope === "crop") root.cropRequested()
                else if (root.scope === "selection" && !backend.hasSelection) root.feedback("请先选中要导出的图形")
                else root.chooseFile(Qt.rect(0,0,0,0))
            } }
        }
    }

    FileDialog {
        id: saveDialog
        fileMode: FileDialog.SaveFile
        defaultSuffix: root.suffix()
        nameFilters: ["导出文件 (*." + root.suffix() + ")"]
        onAccepted: {
            root.feedback(backend.exportFile(selectedFile, root.scope, root.dpi, root.transparentBackground, root.exportCrop) ? "已导出" : "导出失败，请检查路径和范围");
            root.closed();
        }
    }
}
