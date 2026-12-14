import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import QtQuick.Dialogs

TraceDialog {
    id: dialog
    title: "设置"
    width: Math.min(720, parent.width - 48)
    height: Math.min(category >= 3 ? 640 : 553, parent.height - 48)
    property QtObject settings
    property QtObject backend
    property int category: 0
    property QtObject shortcutSource
    property string editingShortcut: ""
    property string shortcutError: ""
    readonly property var categories: ["画布与导航", "R 键手势", "导出", "快捷键", "参考线与吸附"]
    onCategoryChanged: { editingShortcut = ""; shortcutError = "" }
    onClosed: { editingShortcut = ""; shortcutError = "" }

    component Heading: Text {
        font.family: Theme.sans
        font.pixelSize: 19
        font.weight: Font.DemiBold
        color: Theme.ink
    }
    component Label: Text {
        font.family: Theme.sans
        font.pixelSize: 13
        color: Theme.ink
    }
    component Caption: Label {
        color: Theme.inkSoft
        wrapMode: Text.Wrap
    }
    component Rule: Rectangle {
        Layout.fillWidth: true
        Layout.topMargin: 4
        Layout.bottomMargin: 4
        implicitHeight: 1
        color: Theme.divider
    }
    component Choice: Controls.ComboBox {
        Layout.fillWidth: true
        implicitHeight: 36
        font.family: Theme.sans
        font.pixelSize: 13
        textRole: "text"
        valueRole: "value"
        background: Rectangle {
            radius: 9
            color: parent.hovered ? Theme.helpChipBg : Theme.sector
            border.color: parent.visualFocus ? Theme.accent : Theme.divider
        }
    }
    component Action: Controls.Button {
        implicitHeight: 34
        font.family: Theme.sans
        font.pixelSize: 13
        background: Rectangle {
            radius: 9
            color: parent.hovered ? Theme.helpChipBg : Theme.sector
            border.color: parent.visualFocus ? Theme.accent : Theme.divider
        }
    }

    contentItem: RowLayout {
        implicitHeight: 373
        spacing: 20
        Rectangle {
            Layout.preferredWidth: 156
            Layout.fillHeight: true
            radius: 14
            color: Theme.sector
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 8
                spacing: 5
                Repeater {
                    model: dialog.categories
                    Controls.ItemDelegate {
                        required property int index
                        required property string modelData
                        objectName: "settingsCategory" + index
                        Layout.fillWidth: true
                        implicitHeight: 42
                        text: modelData
                        highlighted: dialog.category === index
                        onClicked: dialog.category = index
                        background: Rectangle {
                            radius: 9
                            color: parent.highlighted ? Theme.helpChipBg : parent.hovered ? Theme.surface : "transparent"
                            border.color: parent.visualFocus ? Theme.accent : "transparent"
                        }
                        contentItem: Text {
                            text: parent.text
                            verticalAlignment: Text.AlignVCenter
                            font.family: Theme.sans
                            font.pixelSize: 14
                            font.weight: parent.highlighted ? Font.DemiBold : Font.Normal
                            color: parent.highlighted ? Theme.helpChipInk : Theme.ink
                        }
                    }
                }
                Item { Layout.fillHeight: true }
            }
        }
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: dialog.category

            ColumnLayout {
                spacing: 12
                Heading { text: "画布与导航" }
                Rule {}
                PreferenceSwitch {
                    Layout.fillWidth: true
                    text: "滚轮直接缩放"
                    checked: dialog.settings.wheelZoom
                    onToggled: dialog.settings.wheelZoom = checked
                }
                Caption {
                    Layout.fillWidth: true
                    text: "关闭后，滚轮用于平移。按住 Ctrl 滚动仍可缩放。"
                }
                Item { Layout.fillHeight: true }
            }

            ColumnLayout {
                spacing: 12
                Heading { text: "R 键手势" }
                Rule {}
                RowLayout {
                    Layout.fillWidth: true
                    Label { Layout.fillWidth: true; text: "长按判定（毫秒）" }
                    NumberField {
                        fieldLabel: "长按判定（毫秒）"
                        from: SettingsSchema.ranges.hold[0]; to: SettingsSchema.ranges.hold[1]; stepSize: 20
                        value: dialog.settings.hold
                        onValueModified: dialog.settings.hold = value
                        onScrubValue: value => dialog.settings.hold = value
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Label { Layout.fillWidth: true; text: "连点间隔（毫秒）" }
                    NumberField {
                        fieldLabel: "连点间隔（毫秒）"
                        from: SettingsSchema.ranges.gap[0]; to: SettingsSchema.ranges.gap[1]; stepSize: 20
                        value: dialog.settings.gap
                        onValueModified: dialog.settings.gap = value
                        onScrubValue: value => dialog.settings.gap = value
                    }
                }
                Item { Layout.fillHeight: true }
            }

            ColumnLayout {
                spacing: 9
                Heading { text: "导出" }
                Rule {}
                Label { text: "默认导出位置" }
                RowLayout {
                    Layout.fillWidth: true
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 34
                        radius: 9
                        color: Theme.sector
                        border.color: Theme.divider
                        Label {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            verticalAlignment: Text.AlignVCenter
                            elide: Text.ElideMiddle
                            text: dialog.backend.exportDestination(dialog.settings.exportFolder,
                                                                   dialog.settings.exportNaming,
                                                                   dialog.settings.exportFormat).folderPath
                        }
                    }
                    Action {
                        text: "选择文件夹…"
                        onClicked: {
                            exportFolderDialog.currentFolder = dialog.backend.exportDestination(
                                        dialog.settings.exportFolder, dialog.settings.exportNaming,
                                        dialog.settings.exportFormat).folder
                            exportFolderDialog.open()
                        }
                    }
                    Action { text: "恢复默认"; onClicked: dialog.settings.exportFolder = "" }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Label { Layout.preferredWidth: 102; text: "默认文件名"; Accessible.ignored: true }
                    Choice {
                        objectName: "exportNamingChoice"
                        Accessible.name: "默认文件名"
                        model: [{text:"日期和时间",value:"timestamp"},
                                {text:"紧凑日期和时间",value:"compact-time"},
                                {text:"工程名与画板号",value:"project-board"}]
                        currentIndex: Math.max(0,["timestamp","compact-time","project-board"].indexOf(dialog.settings.exportNaming))
                        onActivated: dialog.settings.exportNaming = currentValue
                    }
                }
                Caption {
                    Layout.fillWidth: true
                    text: "示例  " + dialog.backend.exportDestination(dialog.settings.exportFolder,
                                                                   dialog.settings.exportNaming,
                                                                   dialog.settings.exportFormat).name
                }
                RowLayout {
                    Layout.fillWidth: true
                    Label { Layout.preferredWidth: 102; text: "默认格式" }
                    Choice {
                        Accessible.name: "默认格式"
                        model: [{text:"SVG",value:"svg"},{text:"PDF",value:"pdf"},
                                {text:"PNG",value:"png"},{text:"JPG",value:"jpg"}]
                        currentIndex: Math.max(0,SettingsSchema.choices.exportFormat.indexOf(dialog.settings.exportFormat))
                        onActivated: dialog.settings.exportFormat = currentValue
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Label { Layout.preferredWidth: 102; text: "位图分辨率" }
                    Choice {
                        Accessible.name: "位图分辨率"
                        model: SettingsSchema.choices.exportDpi.map(v=>({text:v+" DPI",value:v}))
                        currentIndex: Math.max(0,SettingsSchema.choices.exportDpi.indexOf(dialog.settings.exportDpi))
                        onActivated: dialog.settings.exportDpi = currentValue
                    }
                }
                PreferenceSwitch {
                    Layout.fillWidth: true
                    text: "默认使用透明背景（SVG、PDF、PNG）"
                    checked: dialog.settings.exportTransparent
                    onToggled: dialog.settings.exportTransparent = checked
                }
                Item { Layout.fillHeight: true }
            }

            ColumnLayout {
                spacing: 8
                RowLayout {
                    Layout.fillWidth: true
                    Heading { Layout.fillWidth: true; text: "快捷键" }
                    Action {
                        text: "全部恢复默认"
                        enabled: dialog.settings.shortcutOverrides !== "{}"
                        onClicked: {
                            dialog.settings.shortcutOverrides = "{}"
                            dialog.editingShortcut = ""
                            dialog.shortcutError = ""
                        }
                    }
                }
                Rule {}
                Caption {
                    Layout.fillWidth: true
                    text: "点击快捷键后按下新组合。Esc 取消录入。"
                }
                Caption {
                    Layout.fillWidth: true
                    text: "R 手势、Esc、画布平移和方向键微移使用固定按键。"
                }
                Caption {
                    Layout.fillWidth: true
                    visible: text.length > 0
                    text: dialog.shortcutError
                    color: Theme.accent
                }
                Controls.ScrollView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    contentWidth: availableWidth
                    Controls.ScrollBar.horizontal.policy: Controls.ScrollBar.AlwaysOff
                    Controls.ScrollBar.vertical.policy: Controls.ScrollBar.AlwaysOn
                    ListView {
                        model: dialog.shortcutSource.shortcutDefinitions
                        spacing: 4
                        delegate: ColumnLayout {
                            id: shortcutRow
                            required property int index
                            required property var modelData
                            width: ListView.view.width - 12
                            spacing: 4
                            Caption {
                                Layout.fillWidth: true
                                Layout.topMargin: 5
                                Layout.bottomMargin: 4
                                visible: shortcutRow.index === 0 || shortcutRow.modelData.group !==
                                         dialog.shortcutSource.shortcutDefinitions[shortcutRow.index - 1].group
                                text: shortcutRow.modelData.group
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                Label { Layout.fillWidth: true; text: shortcutRow.modelData.label }
                                Action {
                                    id: shortcutButton
                                    objectName: "shortcut-" + shortcutRow.modelData.id
                                    Layout.preferredWidth: 160
                                    readonly property bool shortcutCaptureActive: dialog.editingShortcut === shortcutRow.modelData.id
                                    text: shortcutCaptureActive ? "请按下新组合…" : dialog.shortcutSource.shortcutLabel(shortcutRow.modelData.id)
                                    Accessible.name: shortcutRow.modelData.label + "，" + text
                                    onClicked: {
                                        dialog.editingShortcut = shortcutRow.modelData.id
                                        dialog.shortcutError = ""
                                        forceActiveFocus()
                                    }
                                    onActiveFocusChanged: {
                                        if (!activeFocus && shortcutCaptureActive) {
                                            dialog.editingShortcut = ""
                                            dialog.shortcutError = ""
                                        }
                                    }
                                    Keys.onShortcutOverride: function(event) {
                                        if (shortcutCaptureActive) event.accepted = true
                                    }
                                    Keys.onPressed: function(event) {
                                        if (!shortcutCaptureActive) return
                                        event.accepted = true
                                        if (event.isAutoRepeat || [Qt.Key_Control, Qt.Key_Shift, Qt.Key_Alt, Qt.Key_Meta, Qt.Key_AltGr].includes(event.key))
                                            return
                                        if (event.key === Qt.Key_Escape) {
                                            dialog.shortcutError = ""
                                            dialog.editingShortcut = ""
                                            return
                                        }
                                        dialog.shortcutError = dialog.shortcutSource.assignShortcut(shortcutRow.modelData.id, event.key, event.modifiers)
                                        if (!dialog.shortcutError) dialog.editingShortcut = ""
                                    }
                                }
                            }
                        }
                    }
                }
            }
            ColumnLayout {
                spacing: 8
                Heading { text: "参考线与吸附" }
                Rule {}
                PreferenceSwitch {
                    Layout.fillWidth: true
                    implicitHeight: 32
                    text: "智能参考线"
                    checked: dialog.settings.guides
                    onToggled: dialog.settings.guides = checked
                }
                PreferenceSwitch {
                    Layout.fillWidth: true
                    implicitHeight: 32
                    text: "吸附总开关"
                    checked: dialog.settings.snap
                    onToggled: dialog.settings.snap = checked
                }
                PreferenceSwitch {
                    Layout.fillWidth: true
                    implicitHeight: 32
                    text: "对齐点、边、中心与几何关系"
                    checked: dialog.settings.snapPoints
                    onToggled: dialog.settings.snapPoints = checked
                }
                PreferenceSwitch {
                    Layout.fillWidth: true
                    implicitHeight: 32
                    text: "对齐网格"
                    checked: dialog.settings.snapGrid
                    onToggled: dialog.settings.snapGrid = checked
                }
                PreferenceSwitch {
                    Layout.fillWidth: true
                    implicitHeight: 32
                    text: "对齐像素"
                    checked: dialog.settings.snapPixels
                    onToggled: dialog.settings.snapPixels = checked
                }
                RowLayout {
                    Label { Layout.fillWidth: true; text: "吸附容差（屏幕 px）" }
                    NumberField {
                        fieldLabel: "吸附容差（屏幕 px）"
                        from: SettingsSchema.ranges.snapTolerance[0]; to: SettingsSchema.ranges.snapTolerance[1]; stepSize: 1
                        value: dialog.settings.snapTolerance
                        onValueModified: dialog.settings.snapTolerance = value
                        onScrubValue: value => dialog.settings.snapTolerance = value
                    }
                }
                RowLayout {
                    Label { Layout.fillWidth: true; text: "网格间距（画布 px）" }
                    NumberField {
                        fieldLabel: "网格间距（画布 px）"
                        from: SettingsSchema.ranges.gridStep[0]; to: SettingsSchema.ranges.gridStep[1]; stepSize: 1
                        value: dialog.settings.gridStep
                        onValueModified: dialog.settings.gridStep = value
                        onScrubValue: value => dialog.settings.gridStep = value
                    }
                }
                Rule {}
                Caption {
                    Layout.fillWidth: true
                    text: "优先级从高到低为锚点、对齐与等距等尺寸、15° 角度、网格、像素。关闭吸附仍可查看智能参考线。"
                }
                Item { Layout.fillHeight: true }
            }
        }
    }

    FolderDialog {
        id: exportFolderDialog
        title: "选择默认导出位置"
        onAccepted: dialog.settings.exportFolder = selectedFolder
    }
}
