import QtQuick

TraceMenu {
    id: menu
    objectName: "objectContextMenu"
    required property QtObject backend
    required property var shortcutLabel
    signal requested(string operation, string option)

    function openAt(point) {
        const left = Math.max(margins, Math.min(point.x, parent.width - width - margins))
        const below = point.y + 4
        const top = below + height <= parent.height - margins ? below
                                                              : Math.max(margins, point.y - height - 4)
        popup(parent, Qt.point(left, top))
    }

    width: 236

    MenuEntry {
        enabled: false
        selectionHeading: true
        text: menu.backend.selectionLabel
        symbol: "mouse-pointer-2"
        font.weight: Font.DemiBold
    }
    MenuRule {}
    MenuEntry {
        text: "剪切"
        symbol: "scissors"
        shortcut: menu.shortcutLabel("cut")
        onTriggered: menu.requested("cut", "")
    }
    MenuEntry {
        text: "复制"
        symbol: "copy"
        shortcut: menu.shortcutLabel("copy")
        onTriggered: menu.requested("copy", "")
    }
    MenuEntry {
        text: "粘贴"
        shortcut: menu.shortcutLabel("paste")
        enabled: menu.backend.clipboardHasItems
        onTriggered: menu.requested("paste", "")
    }
    MenuEntry {
        objectName: "contextDuplicate"
        text: "创建副本"
        shortcut: menu.shortcutLabel("duplicate")
        onTriggered: menu.requested("duplicate", "")
    }
    MenuRule {}
    TraceMenu {
        submenu: true
        width: 158
        objectName: "contextOrderMenu"
        title: "叠放顺序"
        symbol: "layers"
        MenuEntry { objectName: "contextBringToFront"; text: "置于顶层"; onTriggered: menu.requested("layer", "front") }
        MenuEntry { text: "上移一层"; onTriggered: menu.requested("layer", "up") }
        MenuEntry { text: "下移一层"; onTriggered: menu.requested("layer", "down") }
        MenuEntry { text: "置于底层"; onTriggered: menu.requested("layer", "back") }
    }
    TraceMenu {
        submenu: true
        width: 158
        objectName: "contextAlignMenu"
        title: "对齐"
        symbol: "align-start-vertical"
        enabled: menu.backend.selectedCount > 1
        MenuEntry { text: "左对齐"; onTriggered: menu.requested("align", "left") }
        MenuEntry { text: "水平居中"; onTriggered: menu.requested("align", "center") }
        MenuEntry { text: "右对齐"; onTriggered: menu.requested("align", "right") }
        MenuRule {}
        MenuEntry { text: "顶端对齐"; onTriggered: menu.requested("align", "top") }
        MenuEntry { text: "垂直居中"; onTriggered: menu.requested("align", "middle") }
        MenuEntry { objectName: "contextAlignBottom"; text: "底端对齐"; onTriggered: menu.requested("align", "bottom") }
    }
    MenuEntry {
        text: "水平翻转"
        symbol: "flip-horizontal-2"
        onTriggered: menu.requested("flip", "")
    }
    MenuEntry {
        text: "编组"
        symbol: "group"
        enabled: menu.backend.selectedCount > 1
        shortcut: menu.shortcutLabel("group")
        onTriggered: menu.requested("group", "")
    }
    MenuEntry {
        text: "取消编组"
        symbol: "group"
        enabled: menu.backend.selectionHasGroup
        shortcut: menu.shortcutLabel("ungroup")
        onTriggered: menu.requested("ungroup", "")
    }
    MenuRule {}
    MenuEntry {
        text: "在属性面板编辑"
        symbol: "sliders-horizontal"
        onTriggered: menu.requested("properties", "")
    }
    MenuEntry {
        objectName: "contextExportSelection"
        text: "导出选中图形…"
        symbol: "arrow-up-right"
        onTriggered: menu.requested("export", "")
    }
    MenuRule {}
    MenuEntry {
        text: "删除"
        shortcut: menu.shortcutLabel("remove")
        destructive: true
        onTriggered: menu.requested("remove", "")
    }
}
