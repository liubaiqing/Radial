pragma ComponentBehavior: Bound
import QtQuick

TraceMenu {
    id: menu
    objectName: "objectContextMenu"
    required property QtObject backend
    required property var shortcutLabel
    property var part: ({})
    property bool blank: false
    property var insertionPoint: null
    readonly property bool nodeTarget: !blank && (part.node ?? -1)>=0
    readonly property bool edgeTarget: !blank && !nodeTarget && (part.edge ?? -1)>=0
    readonly property bool localTarget: nodeTarget || edgeTarget
    readonly property bool whole: !blank && !localTarget
    readonly property bool multiple: whole && backend.selectedCount>1
    readonly property var edges: part.edges || []
    readonly property bool closedPath: edges.length>0 && edges[0].from===edges[edges.length-1].to
    property bool canGroup:false
    property bool canUngroup:false
    property bool canDivide:false
    property bool canBoolean: false
    property bool canAlign:false
    property bool canDistribute:false
    property bool useLast:false
    signal requested(string operation, string option)
    signal previewBoolean(string mode)
    width: Math.round(236*Theme.textScale)
    height: Math.min(implicitHeight, Math.max(1,(parent ? parent.height : 720)-2*margins))
    onAboutToShow: contentItem.contentY=0

    function openAt(point, empty=false, at=null) {
        insertionPoint=at
        blank = empty
        const left = Math.max(margins, Math.min(point.x, parent.width - width - margins))
        const below = point.y + 4
        let h = topPadding + bottomPadding
        for(let i=0;i<count;i++) h+=(itemAt(i)?.height ?? 0)
        const top = below + h <= parent.height - margins ? below :
                    Math.max(margins, Math.min(point.y-h-4,parent.height-h-margins))
        popup(parent, Qt.point(left, top))
    }
    function edit(action) {
        backend.command({op:"path.edit",id:part.id,action:action,node:part.node,edge:part.edge})
    }

    component Entry: MenuEntry {
        id: entry
        property bool shown: true
        property string diagram: ""
        visible: shown
        height: shown ? implicitHeight : 0
        enabled: shown
        OperationSymbol {
            visible: entry.diagram!==""
            mode: entry.diagram
            width: 22; height: 22
            x: 6; anchors.verticalCenter: parent.verticalCenter
        }
    }
    component Rule: MenuRule {
        property bool shown: true
        visible: shown
        height: shown ? implicitHeight : 0
    }
    delegate: Entry {
        shown: subMenu && (objectName==="contextBooleanMenuEntry" ? menu.multiple && menu.canBoolean :
                           objectName==="contextAlignMenuEntry" ? menu.multiple && menu.canAlign : menu.whole)
    }

    Entry {
        enabled: false
        selectionHeading: true
        text: menu.blank ? "画布" : menu.nodeTarget ? "节点 " + (menu.part.node+1)
              : menu.edgeTarget ? "边 " + (menu.part.edge+1) : menu.backend.selectionLabel
        symbol: "mouse-pointer-2"
        font.weight: Font.DemiBold
    }
    Rule {}
    Entry { shown: menu.blank; text: "全选"; enabled: shown && menu.backend.itemCount>0; shortcut: menu.shortcutLabel("selectAll"); onTriggered: menu.requested("selectAll","") }
    Entry { shown: menu.blank; text: "适应窗口"; onTriggered: menu.requested("fit","") }
    Entry { shown: menu.blank; text: "重回中心"; onTriggered: menu.requested("resetCenter","") }

    component Mode: Entry {
        shown: menu.nodeTarget && !!menu.part.pairedHandles
        objectName: "nodeMode-"+diagram
        currentChoice: menu.part.nodeMode===diagram
        shortcut: currentChoice ? "✓" : ""
        onTriggered: menu.backend.editPart({nodeMode:diagram})
    }
    Mode { diagram:"corner"; text:"角点" }
    Mode { diagram:"smooth"; text:"平滑" }
    Mode { diagram:"symmetric"; text:"对称" }
    Rule { shown: menu.nodeTarget && !!menu.part.pairedHandles }
    Entry {
        shown: menu.localTarget
        text: menu.nodeTarget ? "编辑坐标…" : "编辑边线…"
        onTriggered: menu.requested("inspect","")
    }
    Entry {
        objectName: "contextJoinNode"
        shown: menu.nodeTarget && menu.backend.selectedPathAction().op==="path.join"
        text: "连接重合端点"
        onTriggered: {
            const request=menu.backend.selectedPathAction()
            if (request.op==="path.join") menu.backend.command(request)
        }
    }
    Entry {
        shown: menu.nodeTarget && !!menu.part.canBreak
        objectName: "contextBreakNode"
        text: "在此断开"
        onTriggered: menu.backend.command({op:"path.open",id:menu.part.id,node:menu.part.node})
    }
    Entry {
        shown: menu.nodeTarget && !!menu.part.editablePath
        enabled: shown && (menu.part.nodes || []).length>(menu.closedPath ? 3 : 2)
        objectName: "contextRemoveNode"
        destructive: enabled
        text: "删除节点"
        detail: shown && !enabled ? "需保留足够的路径节点" : ""
        onTriggered: menu.edit("remove")
    }
    Entry {
        shown: menu.edgeTarget && !!menu.part.editablePath && !!menu.insertionPoint
        objectName: "contextInsertAt"
        text:"在点击处插入节点"
        onTriggered: menu.backend.command({op:"path.edit",id:menu.part.id,action:"insert",edge:menu.part.edge,at:menu.insertionPoint})
    }
    Entry {
        shown: menu.edgeTarget && !!menu.part.editablePath
        objectName: "contextInsertNode"
        text: "插入中点"
        onTriggered: menu.edit("insert")
    }
    Entry {
        shown: menu.edgeTarget && !!menu.part.editablePath
        readonly property bool curved: !!menu.edges[menu.part.edge]?.curved
        text: curved ? "转为直线" : "转为曲线"
        onTriggered: menu.edit(curved ? "line" : "curve")
    }
    Rule { shown: menu.localTarget }
    Entry {
        shown: menu.localTarget && !!menu.part.editablePath
        text: "反转路径方向"
        onTriggered: menu.edit("reverse")
    }
    Entry { shown: menu.localTarget; text: "选择整个图形"; onTriggered: menu.requested("whole","") }

    Entry { shown: menu.whole; text: "剪切"; symbol:"scissors"; shortcut:menu.shortcutLabel("cut"); onTriggered:menu.requested("cut","") }
    Entry { shown: menu.whole; text: "复制"; symbol:"copy"; shortcut:menu.shortcutLabel("copy"); onTriggered:menu.requested("copy","") }
    Entry { shown: menu.whole; objectName:"contextDuplicate"; text:"创建副本"; shortcut:menu.shortcutLabel("duplicate"); onTriggered:menu.requested("duplicate","") }
    Entry { shown: !menu.localTarget && menu.backend.clipboardHasItems; text:"粘贴"; shortcut:menu.shortcutLabel("paste"); onTriggered:menu.requested("paste","") }
    Rule { shown: menu.whole }

    component BooleanEntry: Entry {
        objectName: "boolean-"+diagram
        onHighlightedChanged: if (enabled) menu.previewBoolean(highlighted ? diagram : "")
        onTriggered: {
            menu.previewBoolean("")
            menu.requested("boolean",diagram)
        }
    }
    TraceMenu {
        submenu: true
        objectName: "contextBooleanMenu"
        title: "形状运算"
        width: Math.round(210*Theme.textScale)
        onAboutToHide: menu.previewBoolean("")
        BooleanEntry { diagram:"union"; text:"合并成一个"; shortcut:"联集" }
        BooleanEntry { diagram:"subtract"; text:"减去上层"; detail:"从底层挖去上层覆盖区域"; shortcut:"差集" }
        BooleanEntry { diagram:"intersect"; text:"只留重叠"; shortcut:"交集" }
        BooleanEntry { diagram:"xor"; text:"去掉重叠"; shortcut:"排除" }
        BooleanEntry { diagram:"divide"; text:"分成小块"; shortcut:"分割"; shown: menu.canDivide }
    }
    TraceMenu {
        submenu: true
        width: Math.round(180*Theme.textScale)
        objectName: "contextAlignMenu"
        title: menu.useLast ? "对齐到最后选中项" : "对齐与分布"
        symbol: "align-start-vertical"
        enabled: menu.backend.selectedCount > 1
        MenuEntry { text: "左对齐"; onTriggered: menu.requested("align", "left") }
        MenuEntry { text: "水平居中"; onTriggered: menu.requested("align", "center") }
        MenuEntry { text: "右对齐"; onTriggered: menu.requested("align", "right") }
        MenuRule {}
        MenuEntry { text: "顶端对齐"; onTriggered: menu.requested("align", "top") }
        MenuEntry { text: "垂直居中"; onTriggered: menu.requested("align", "middle") }
        MenuEntry { objectName: "contextAlignBottom"; text: "底端对齐"; onTriggered: menu.requested("align", "bottom") }
        Rule { shown:menu.canDistribute }
        Entry { shown: menu.canDistribute; text:"水平等间距"; onTriggered:menu.requested("align","spaceX") }
        Entry { shown: menu.canDistribute; text:"垂直等间距"; onTriggered:menu.requested("align","spaceY") }
    }
    Entry { shown:menu.whole && menu.canGroup; text:"编组"; symbol:"group"; shortcut:menu.shortcutLabel("group"); onTriggered:menu.requested("group","") }
    Entry { shown:menu.whole && menu.canUngroup; text:"取消编组"; symbol:"group"; shortcut:menu.shortcutLabel("ungroup"); onTriggered:menu.requested("ungroup","") }
    Rule { shown: menu.multiple || (menu.whole && menu.canUngroup) }
    TraceMenu {
        submenu: true
        width: Math.round(158*Theme.textScale)
        objectName: "contextOrderMenu"
        title: "叠放顺序"
        symbol: "layers"
        MenuEntry { objectName: "contextBringToFront"; text: "置于顶层"; onTriggered: menu.requested("layer", "front") }
        MenuEntry { text: "上移一层"; onTriggered: menu.requested("layer", "up") }
        MenuEntry { text: "下移一层"; onTriggered: menu.requested("layer", "down") }
        MenuEntry { text: "置于底层"; onTriggered: menu.requested("layer", "back") }
    }
    TraceMenu {
        submenu:true
        width: Math.round(158*Theme.textScale)
        objectName:"contextFlipMenu"
        title:"翻转"
        symbol:"flip-horizontal-2"
        MenuEntry { text:"左右翻转"; onTriggered:menu.requested("flip","horizontal") }
        MenuEntry { text:"上下翻转"; onTriggered:menu.requested("flip","vertical") }
    }
    Entry { shown:menu.whole; objectName:"contextArray"; text:"重复排列…"; diagram:"linear"; onTriggered:menu.requested("array","") }
    Rule { shown: menu.whole }
    Entry { shown:menu.whole; objectName:"saveLocalComponent"; text:"保存到我的元件…"; onTriggered:menu.requested("saveLocal","") }
    Entry { shown:menu.whole; objectName:"contextExportSelection"; text:"导出选中图形…"; symbol:"arrow-up-right"; onTriggered:menu.requested("export","") }
    Rule { shown: menu.whole }
    Entry { shown:menu.whole; text:"删除图形"; destructive:true; shortcut:menu.shortcutLabel("remove"); onTriggered:menu.requested("remove","") }
}
