import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts

Item {
    id: root
    property QtObject backend
    required property Item popupHost
    signal canvasFocusRequested()
    readonly property alias layerMenu: contextMenu
    readonly property alias deleteDialog: layerDelete
    readonly property bool menuOpen: contextMenu.visible || layerDelete.visible
    property var rows: []
    property string selectionAnchor: ""
    property string editingId: ""
    property string dragId: ""
    property string dropId: ""
    property string placement: ""
    property point dragPoint
    property string nameClickId: ""
    property real nameClickAt: 0
    property point nameClickPoint
    property var selectedTargets: []
    readonly property bool allExpanded: rows.some(row => row.group) &&
                                        rows.every(row => !row.group || row.expanded)
    readonly property bool allLocked: rows.length > 0 && rows.every(row => row.locked)
    readonly property bool allVisible: rows.length > 0 && rows.every(row => !row.hidden)

    function refresh() {
        const next = backend.layerList()
        rows = next
        const collapsed = new Set()
        const visibleRows = []
        const selected = new Set(next.filter(row => row.selected).map(row => row.id))
        const covered = new Set()
        const targets = []
        for (const row of next) {
            if (covered.has(row.parent)) covered.add(row.id)
            else if (selected.has(row.id)) { covered.add(row.id); targets.push(row) }
            if (collapsed.has(row.parent)) collapsed.add(row.id)
            else {
                visibleRows.push(row)
                if (row.group && !row.expanded) collapsed.add(row.id)
            }
        }
        selectedTargets = targets
        for (let i = 0; i < visibleRows.length; ++i) {
            const row = visibleRows[i]
            if (i < layerModel.count && layerModel.get(i).layerId === row.id) {
                layerModel.set(i, dataForRow(row))
            } else {
                let old = i + 1
                while (old < layerModel.count && layerModel.get(old).layerId !== row.id) ++old
                if (old === layerModel.count || i >= layerModel.count) layerModel.insert(i, dataForRow(row))
                else {
                    layerModel.move(old, i, 1)
                    layerModel.set(i, dataForRow(row))
                }
            }
        }
        if (layerModel.count > visibleRows.length)
            layerModel.remove(visibleRows.length, layerModel.count - visibleRows.length)
        if (editingId && !visibleRows.some(row => row.id === editingId)) editingId = ""
    }

    function dataForRow(row) {
        return { layerId: row.id, layerParent: row.parent, label: row.label, kind: row.kind,
            depth: row.depth, group: row.group, expanded: row.expanded, selected: row.selected,
            ownHidden: row.hidden, ownLocked: row.locked,
            effectivelyHidden: row.effectivelyHidden, effectivelyLocked: row.effectivelyLocked }
    }

    function revealGroup(id) {
        const layers = backend.layerList()
        const byId = new Map(layers.map(row => [row.id,row]))
        const ancestors = []
        for (let row=byId.get(id); row && row.group; row=byId.get(row.parent)) {
            if (!row.expanded) ancestors.unshift(row.id)
        }
        ancestors.forEach(key=>backend.setLayerFlag(key,"expanded",true))
        refresh()
        for (let i=0;i<layerModel.count;i++) {
            if (layerModel.get(i).layerId!==id) continue
            list.positionViewAtIndex(i,ListView.Beginning)
            break
        }
    }
    function selectRow(index, modifiers) {
        const id = layerModel.get(index).layerId
        let ids = [id]
        if (modifiers & Qt.ShiftModifier) {
            let anchor = 0
            while (anchor < layerModel.count && layerModel.get(anchor).layerId !== selectionAnchor) ++anchor
            if (anchor < layerModel.count) {
                ids = []
                for (let i = Math.min(anchor, index); i <= Math.max(anchor, index); ++i)
                    ids.push(layerModel.get(i).layerId)
            }
        } else {
            if (modifiers & Qt.ControlModifier) {
                ids = rows.filter(row => row.selected).map(row => row.id)
                ids = ids.includes(id) ? ids.filter(value => value !== id) : ids.concat([id])
            }
            selectionAnchor = id
        }
        backend.selectLayers(ids)
        refresh()
        canvasFocusRequested()
    }

    function updateDrag(point) {
        dragPoint = point
        dropId = ""
        placement = ""
        if (!list.contains(point)) {
            if (dropZone.contains(list.mapToItem(dropZone,point.x,point.y))) placement = "root"
            return
        }
        const index = list.indexAt(point.x, point.y + list.contentY)
        if (index < 0) {
            placement = "root"
            return
        }
        const row = layerModel.get(index)
        for (let parent = row.layerId; parent;) {
            if (parent === dragId) return
            const info = rows.find(entry => entry.id === parent)
            parent = info ? info.parent : ""
        }
        dropId = row.layerId
        const fraction = (point.y + list.contentY - index * 36) / 36
        placement = row.group && fraction > .27 && fraction < .73 ? "into" :
                    fraction < .5 ? "before" : "after"
    }

    function clearDrag() { dragId = ""; dropId = ""; placement = "" }
    function resetInteraction() {
        clearDrag()
        editingId = ""
        selectionAnchor = ""
        nameClickId = ""
        contextMenu.close()
        layerDelete.close()
    }

    TraceMenu {
        id: contextMenu
        objectName: "layerContextMenu"
        parent: root.popupHost
        width: 205
        property string targetLabel: ""
        onClosed: if (!layerDelete.visible) root.canvasFocusRequested()

        MenuEntry {
            enabled: false
            selectionHeading: true
            symbol: "layers"
            text: root.selectedTargets.length > 1 ? "已选 " + root.selectedTargets.length + " 项" : contextMenu.targetLabel
        }
        MenuRule {}
        MenuEntry {
            objectName: "layerContextGroup"
            text: "编组"
            symbol: "group"
            enabled: root.selectedTargets.length >= 2
            onTriggered: { root.backend.command({op:"group"}); root.refresh() }
        }
        MenuEntry {
            objectName: "layerContextUngroup"
            text: "取消编组"
            symbol: "folder-open"
            enabled: root.selectedTargets.some(row => row.group)
            onTriggered: { root.backend.command({op:"ungroup"}); root.refresh() }
        }
        MenuRule {}
        MenuEntry {
            objectName: "layerContextDelete"
            text: root.selectedTargets.length === 1 && root.selectedTargets[0].group ? "删除组" :
                  root.selectedTargets.length > 1 ? "删除所选图层" : "删除图层"
            symbol: "trash"
            destructive: true
            enabled: root.selectedTargets.length > 0
            onTriggered: {
                layerDelete.targets = root.selectedTargets.slice()
                layerDelete.open()
            }
        }
    }

    TraceDialog {
        id: layerDelete
        objectName: "layerDeletePrompt"
        parent: root.popupHost
        property var targets: []
        readonly property bool includesGroup: targets.some(row => row.group)
        title: targets.length === 1 && includesGroup ? "删除组？" : "删除图层？"
        confirmText: "删除"
        cancellable: true
        destructive: true
        contentItem: Text {
            text: (layerDelete.targets.length === 1 ? "删除「" + layerDelete.targets[0].label + "」。" :
                  "删除选中的 " + layerDelete.targets.length + " 项。") +
                  (layerDelete.includesGroup ? "组内的所有图层也会被删除。" : "")
            wrapMode: Text.Wrap
            color: Theme.ink
            font.family: Theme.sans
            font.pixelSize: 14
            topPadding: 16; bottomPadding: 16
        }
        onAccepted: { root.backend.deleteLayers(targets.map(row => row.id)); root.refresh() }
        onClosed: root.canvasFocusRequested()
    }

    ListModel { id: layerModel }
    Timer {
        interval: 30; repeat: true; running: root.dragId !== ""
        onTriggered: {
            const y = root.dragPoint.y
            if (y < 0 || y >= list.height) return
            const scroll = y < 24 ? -8 : y > list.height - 24 ? 8 : 0
            const next = Math.max(0, Math.min(list.contentHeight - list.height, list.contentY + scroll))
            if (scroll && next !== list.contentY) {
                list.contentY = next
                root.updateDrag(root.dragPoint)
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 38
            spacing: 5
            IconButton {
                objectName: "toggleLayerGroups"
                size: 30; iconSize: 17
                icon: root.allExpanded ? "expand-all" : "collapse-all"
                selected: root.allExpanded
                enabled: root.rows.some(row => row.group)
                tip: root.allExpanded ? "折叠所有组" : "展开所有组"
                Accessible.name: tip
                onClicked: { root.backend.setLayerFlag("", "expanded", !root.allExpanded); root.refresh() }
            }
            IconButton {
                objectName: "toggleLayerLocks"
                size: 30; iconSize: 17
                icon: root.allLocked ? "lock" : "unlock"
                selected: root.allLocked
                enabled: root.rows.length > 0
                tip: root.allLocked ? "解锁所有图层" : "锁定所有图层"
                Accessible.name: tip
                onClicked: { root.backend.setLayerFlag("", "locked", !root.allLocked); root.refresh() }
            }
            IconButton {
                objectName: "toggleLayerVisibility"
                size: 30; iconSize: 17
                icon: root.allVisible ? "eye" : "eye-off"
                selected: root.allVisible
                enabled: root.rows.length > 0
                tip: root.allVisible ? "隐藏所有图层" : "显示所有图层"
                Accessible.name: tip
                onClicked: { root.backend.setLayerFlag("", "hidden", root.allVisible); root.refresh() }
            }
            Item { Layout.fillWidth: true }
        }
        Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.divider }
        ListView {
            id: list
            objectName: "layerTree"
            Layout.fillHeight: true
            Layout.fillWidth: true
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: layerModel
            Controls.ScrollBar.vertical: Controls.ScrollBar { policy: Controls.ScrollBar.AsNeeded }
            delegate: Item {
                id: row
                required property int index
                required property string layerId
                required property string label
                required property string kind
                required property int depth
                required property bool group
                required property bool expanded
                required property bool selected
                required property bool ownHidden
                required property bool ownLocked
                required property bool effectivelyHidden
                required property bool effectivelyLocked
                objectName: "layerRow-" + layerId
                width: list.width - 4
                height: 36
                readonly property real indent: Math.min(depth, 9) * 16
                readonly property bool editing: root.editingId === layerId
                HoverHandler { id: rowHover }
                Rectangle {
                    anchors.fill: parent
                    anchors.margins: 3
                    radius: 6
                    color: root.dropId === row.layerId && root.placement === "into" ? Theme.sectorHot :
                           row.selected ? Theme.helpChipBg : rowHover.hovered ? Theme.sector : "transparent"
                }
                Rectangle { visible: row.depth > 0; x: row.indent + 5; width: 1; height: parent.height; color: Theme.divider }
                Rectangle {
                    visible: root.dropId === row.layerId && ["before","after"].includes(root.placement)
                    x: row.indent + 7; width: row.width - x; height: 2; radius: 1; color: Theme.accent; z: 3
                    y: root.placement === "before" ? 0 : row.height - height
                }
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: row.indent + 3; anchors.rightMargin: 6
                    spacing: 3
                    Icon { name: "grip"; Layout.preferredWidth: 12; Layout.preferredHeight: 14; opacity: rowHover.hovered ? .7 : 0; color: Theme.inkSoft }
                    Item {
                        id: foldArea
                        objectName: "layerFold-" + row.layerId
                        Layout.preferredWidth: 18; Layout.preferredHeight: 26
                        Accessible.name: row.expanded ? "折叠此组" : "展开此组"
                        Icon {
                            anchors.centerIn: parent
                            name: row.expanded ? "chevron-down" : "chevron-right"
                            visible: row.group; color: Theme.inkSoft; width: 13; height: 13
                        }
                    }
                    Icon {
                        name: row.group ? (row.expanded ? "folder-open" : "folder") :
                              ({"rect":"square","ellipse":"circle","path":"minus","curve":"spline",
                                "arrow":"move-up-right","text":"type","formula":"type","symbol":"component"})[row.kind] || "square"
                        Layout.preferredWidth: 16; Layout.preferredHeight: 16
                        color: row.effectivelyHidden ? Theme.inkMuted : Theme.gestureIcon
                    }
                    Item {
                        id: nameBox
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Text {
                            objectName: "layerName-" + row.layerId
                            anchors.verticalCenter: parent.verticalCenter; width: parent.width
                            elide: Text.ElideRight; visible: !row.editing
                            text: row.label; font.family: Theme.sans; font.pixelSize: 13
                            font.weight: row.group ? Font.DemiBold : Font.Normal
                            color: row.effectivelyHidden ? Theme.inkMuted : row.selected ? Theme.helpChipInk : Theme.ink
                        }
                        Controls.TextField {
                            id: nameEditor
                            objectName: "layerRenameInput-" + row.layerId
                            anchors.verticalCenter: parent.verticalCenter
                            width: parent.width; height: 28
                            visible: row.editing
                            maximumLength: 160
                            Accessible.name: "图层名称"
                            font.family: Theme.sans; font.pixelSize: 13
                            selectByMouse: true
                            background: Rectangle { radius: 5; color: Theme.surface; border.color: Theme.accent }
                            onVisibleChanged: if (visible) {
                                text = row.label
                                forceActiveFocus()
                                selectAll()
                            }
                            function finish(commit, returnFocus) {
                                if (!row.editing) return
                                const value = text.trim()
                                root.editingId = ""
                                if (commit && value && value !== row.label) root.backend.renameLayer(row.layerId,value)
                                root.refresh()
                                if (returnFocus) root.canvasFocusRequested()
                            }
                            onAccepted: finish(true, true)
                            onActiveFocusChanged: if (!activeFocus && visible) finish(true, false)
                            Keys.onEscapePressed: event => { finish(false, true); event.accepted = true }
                        }
                    }
                    IconButton {
                        objectName: "layerLock-" + row.layerId
                        size: 25; iconSize: 15; icon: row.effectivelyLocked ? "lock" : "unlock"
                        iconColor: row.ownLocked ? Theme.accent : Theme.inkMuted
                        tip: row.ownLocked ? "解锁" : row.effectivelyLocked ? "继承父组锁定" : "锁定"
                        Accessible.name: tip
                        onClicked: { root.backend.setLayerFlag(row.layerId,"locked",!row.ownLocked); root.refresh() }
                    }
                    IconButton {
                        objectName: "layerEye-" + row.layerId
                        size: 25; iconSize: 15; icon: row.effectivelyHidden ? "eye-off" : "eye"
                        iconColor: row.ownHidden ? Theme.accent : Theme.inkMuted
                        tip: row.ownHidden ? "显示" : row.effectivelyHidden ? "继承父组隐藏" : "隐藏"
                        Accessible.name: tip
                        onClicked: { root.backend.setLayerFlag(row.layerId,"hidden",!row.ownHidden); root.refresh() }
                    }
                }
                MouseArea {
                    anchors.fill: parent
                    acceptedButtons: Qt.RightButton
                    enabled: !row.editing
                    z: 3
                    onClicked: mouse => {
                        if (!row.selected) root.selectRow(row.index,Qt.NoModifier)
                        root.nameClickId = ""
                        contextMenu.targetLabel = row.label
                        contextMenu.popup(root.popupHost,mapToItem(root.popupHost,mouse.x,mouse.y))
                    }
                }
                MouseArea {
                    id: selectionPointer
                    anchors.left: parent.left; anchors.right: parent.right
                    anchors.top: parent.top; anchors.bottom: parent.bottom
                    anchors.rightMargin: 61
                    z: 2
                    enabled: !row.editing
                    preventStealing: true
                    cursorShape: root.dragId === row.layerId ? Qt.ClosedHandCursor : Qt.ArrowCursor
                    property point pressAt
                    property bool didDrag: false
                    onPressed: mouse => { didDrag = false; pressAt = Qt.point(mouse.x, mouse.y) }
                    onPositionChanged: mouse => {
                        if (!pressed) return
                        if (!root.dragId && Math.hypot(mouse.x - pressAt.x, mouse.y - pressAt.y) > Qt.styleHints.startDragDistance) {
                            didDrag = true
                            root.dragId = row.layerId
                        }
                        if (root.dragId) root.updateDrag(mapToItem(list,mouse.x,mouse.y))
                    }
                    onReleased: mouse => {
                        if (!root.dragId) return
                        root.updateDrag(mapToItem(list,mouse.x,mouse.y))
                        const source = root.dragId, target = root.dropId, where = root.placement
                        root.clearDrag()
                        if (where) { root.backend.moveLayer(source,target,where); root.refresh() }
                    }
                    onCanceled: root.clearDrag()
                    onClicked: mouse => {
                        if (didDrag) return
                        if (row.group && foldArea.contains(mapToItem(foldArea,mouse.x,mouse.y))) {
                            root.nameClickId = ""
                            root.backend.setLayerFlag(row.layerId,"expanded",!row.expanded)
                            root.refresh()
                            return
                        }
                        const point = mapToItem(nameBox,mouse.x,mouse.y)
                        const onName = !mouse.modifiers && nameBox.contains(point)
                        const now = Date.now()
                        if (onName && root.nameClickId === row.layerId &&
                                now - root.nameClickAt <= Qt.styleHints.mouseDoubleClickInterval &&
                                Math.hypot(point.x-root.nameClickPoint.x,point.y-root.nameClickPoint.y) <= Qt.styleHints.startDragDistance) {
                            root.nameClickId = ""
                            root.editingId = row.layerId
                            return
                        }
                        root.nameClickId = onName ? row.layerId : ""
                        root.nameClickAt = now
                        root.nameClickPoint = point
                        root.selectRow(row.index,mouse.modifiers)
                    }
                }
            }
            Text {
                anchors.centerIn: parent
                visible: layerModel.count === 0
                text: "此画板还没有图层"
                font.family: Theme.sans; font.pixelSize: 13; color: Theme.inkSoft
            }
        }
        Rectangle {
            id: dropZone
            Layout.fillWidth: true
            Layout.preferredHeight: 28
            visible: root.dragId !== ""
            radius: 6
            color: root.placement === "root" ? Theme.helpChipBg : Theme.sector
            Text { anchors.centerIn: parent; text: "拖到列表空白处，移至最底层"; font.family: Theme.sans; font.pixelSize: 11; color: Theme.helpChipInk }
        }
        Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.divider }
        Text {
            Layout.fillWidth: true
            Layout.leftMargin: 4; Layout.topMargin: 8
            text: (root.selectedTargets.length ? "已选 "+root.selectedTargets.length+" 项 · " : "") +
                  "Ctrl 多选 / Shift 连选 · 右键管理"
            elide: Text.ElideRight; font.family: Theme.sans; font.pixelSize: 11; color: Theme.inkSoft
        }
    }
}
