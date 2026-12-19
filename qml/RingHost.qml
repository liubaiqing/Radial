import QtQuick
import QtQuick.Shapes
import QtQuick.Controls as Controls

// R 键三环：状态机 + 环定位 + 转鼓滚动 + 学科切换（规范 §5 §6）
Item {
    id: host
    z: opened ? 200 : 0
    property bool keyboardSelection: false
    anchors.fill: parent

    property QtObject backend
    property string alignIssue: ""
    property bool objectsSelected: false
    property bool busy: false                 // 拖动或未完成的多点路径期间不启动手势
    property bool inputActive: false          // 输入框/输入法组合期间不启动手势
    property bool demoFrozen: false           // 离屏截图时锁住热区，避免鼠标悬停覆盖

    property int holdMs: SettingsSchema.defaults.hold
    property int tapWindowMs: SettingsSchema.defaults.gap
    property real ringSize: Theme.ringDiameter

    readonly property alias scrollProgress: ring.lapProgress
    readonly property string activeRing: opened ? ringName : ""

    signal toolPicked(string tool)
    signal objectRequested(string action)
    signal componentRequested(string symbol)
    signal localRequested(string name)
    property var localNames: []
    function refreshLocal() {
        if (!backend) return
        const result=backend.command({op:"library",action:"list"})
        localNames=result.names || []
        if (!localNames.length && subject==="我的") pickSubject("常用")
    }
    Connections {
        target: host.backend
        function onLibraryChanged() { host.refreshLocal() }
    }

    // ---- 内部状态 ----
    property bool opened: false
    property bool subMenu: false
    property real subAngle: 0
    property int subIndex: -1
    property bool subKeyboard: false
    readonly property var curveChoices: [
        {name:"二次贝塞尔曲线", description:"单点控制曲线形状", tool:"curve", ink:"M2 19 Q14 -3 26 19 M1 18h2v2h-2z M25 18h2v2h-2z", guide:"M2 19 L14 -3 L26 19 M13 -3h2"},
        {name:"三次贝塞尔曲线", description:"多切线控制柄细调", tool:"cubic", ink:"M2 19 C10 19 18 3 26 3 M1 18h2v2h-2z M25 2h2v2h-2z", guide:"M2 19h8 M18 3h8 M10 17v4 M18 1v4"},
        {name:"过点样条", description:"任意锚点绘制曲线", tool:"spline", ink:"M2 19 C6 16 6 5 10 5 S16 20 20 17 Q24 14 26 4 M9 4h2v2h-2z M19 16h2v2h-2z", guide:""},
        {name:"三点圆弧", description:"三点确定一个圆", tool:"arc", ink:"M2 19 A12 12 0 0 1 26 19 M1 18h2v2h-2z M13 6h2v2h-2z M25 18h2v2h-2z", guide:""}
    ]
    readonly property var cutChoices: [
        {name:"含边切割", description:"自动补齐切口描边", tool:"cutBordered",
         ink:"M2 1H26L2 21Z M26 6V23H6Z", guide:"M1 25L28 2"},
        {name:"无边切割", description:"保留开放切口", tool:"cut",
         ink:"M2 21V1H26 M26 6V23H6", guide:"M1 25L28 2"}
    ]
    readonly property string subAction: ringName==="main" ? "cut" : "curve"
    readonly property var subChoices: subAction==="cut" ? cutChoices : curveChoices
    readonly property real subOuter: 216
    readonly property real subInner: 165
    function subBoundary(index) { return subAngle - ring.step/2 + index*ring.step/subChoices.length }
    function subHit(point, includePassage = false) {
        const local = ring.mapFromItem(host,point.x,point.y);
        const dx = local.x-165, dy = local.y-165;
        const radius = Math.hypot(dx,dy);
        if (radius < (includePassage ? ring.sectorInnerRadius : subInner) || radius > subOuter) return -1;
        const angle = ring.wrap(Math.atan2(dx,-dy)-subBoundary(0),2*Math.PI);
        const unit = ring.step/subChoices.length;
        const i = Math.floor(angle/unit);
        const within = angle-i*unit;
        return i < subChoices.length && (includePassage || (within >= .014 && within <= unit-.014)) ? i : -1;
    }
    function clearSubmenu() {
        subMenu = false;
        subIndex = -1;
        subKeyboard = false;
        keyboardSelection = false;
        hot = -1;
    }
    function dismissSubmenu() {
        clearSubmenu();
        if (!pinned) closeRing();
    }
    function selectSubtool(index) {
        if (index < 0 || index >= subChoices.length) return;
        const choice=subChoices[index];
        dismissSubmenu();
        toolPicked(choice.tool);
    }
    function openSubmenu() {
        if (subMenu || subEntryIndex < 0) return;
        shiftAnim.stop();
        for (let i=0; i<ring.visiblePieces; ++i) {
            if (ring.pieceEntry(i) === subEntryIndex) {
                subAngle = ring.pieceAngle(i);
                break;
            }
        }
        subMenu = true;
        hot = subEntryIndex;
        subKeyboard = keyboardSelection;
        subIndex = keyboardSelection ? 0 : -1;
    }
    property bool pinned: false
    property bool pinnedKeyDown: false
    property real pinnedKeyStarted: 0
    property bool draggingCenter: false
    property point dragOffset
    property string ringName: "main"
    property int taps: 0
    property real lastTap: 0
    property bool held: false
    property point anchor: Qt.point(0, 0)
    property point cursor: Qt.point(0, 0)
    property int hot: -1
    property real shift: 0
    property real shiftTo: 0
    readonly property bool shifting: shiftAnim.running
    property string subject: "常用"

    readonly property var subjects: localNames.length ? ["常用","物理","数学","化学","我的"] : ["常用","物理","数学","化学"]

    readonly property var mainEntries: [
        { label: "选择", icon: "mouse-pointer-2", action: "select" },
        null,
        null,
        null,
        { label: "文字", icon: "type", action: "text" },
        { label: "切割", icon: "scissors", action: "cut" },
        null,
        null
    ]

    readonly property var commonTools: [
        { label: "折线", icon: "pen-tool", action: "pen" },
        { label: "曲线", icon: "spline", action: "curve" },
        { label: "直线", icon: "minus", action: "line" },
        { label: "箭头", icon: "move-up-right", action: "arrow" },
        { label: "椭圆", icon: "circle", action: "ellipse" }
    ]

    readonly property var objectEntries: [
        { label: "置于顶层", icon: "bring-to-front", action: "front" },
        { label: "上移一层", icon: "layers-2", action: "up" },
        { label: "左对齐", icon: "align-start-vertical", action: "left", reason:alignIssue },
        { label: "水平居中", icon: "align-center-vertical", action: "center", reason:alignIssue },
        { label: "置于底层", icon: "send-to-back", action: "back" },
        { label: "下移一层", icon: "layers", action: "down" },
        { label: "复制", icon: "copy", action: "copy" },
        { label: "水平翻转", icon: "flip-horizontal-2", action: "flip" }
    ]

    readonly property var libraryEntries: {
        if (subject==="我的")
            return localNames.map(name=>({label:name.length>6?name.slice(0,5)+"…":name,icon:"component",action:"local:"+name}))
        if (subject === "常用")
            return commonTools;
        const list = [];
        if (!backend)
            return list;
        const names = backend.componentCatalog()[subject] || [];
        for (let i = 0; i < names.length; ++i) {
            const preview = backend.componentPreview(names[i]);
            list.push({ label: names[i], icon: "component", action: "add:" + names[i],
                        d: preview.d || "", w: preview.w || 60, h: preview.h || 55 });
        }
        return list;
    }

    readonly property var entries: ringName === "main" ? mainEntries
                                 : ringName === "object" ? objectEntries
                                 : libraryEntries

    readonly property int subEntryIndex: entries.findIndex(entry => entry && entry.action === subAction)
    readonly property bool canRotate: ringName === "object" || entries.length > 8
    readonly property real scaleFactor: ringSize / 330
    readonly property point ringOrigin: {
        const half = ringSize / 2;
        const topPad = ringName === "library" ? 58 : 8;
        const bottomPad = pinned ? 126 : ringName==="main" ? (subOuter-165)*scaleFactor+8 : 8;
        // 环固定在按下 R 时的位置，指针移动只切热区，不拖动环
        // Leave room for the submenu before hover so the target does not move.
        const rightExtent = ringName === "library" ? subOuter * scaleFactor : half;
        const leftExtent = ringName === "main" ? subOuter * scaleFactor : half;
        const x = Math.max(leftExtent + 8, Math.min(host.width - rightExtent - 8, anchor.x));
        const y = Math.max(half + topPad, Math.min(host.height - half - bottomPad, anchor.y));
        return Qt.point(x - half, y - half);
    }

    Timer {
        id: holdTimer
        interval: host.holdMs
        onTriggered: {
            if (host.held)
                host.openRing();
        }
    }

    NumberAnimation {
        id: shiftAnim
        target: host
        property: "shift"
        duration: 180
        easing.type: Easing.OutCubic
        onFinished: {
            const count = host.entries.length;
            if (count) {
                host.shiftTo = ((host.shiftTo % count) + count) % count;
                host.shift = host.shiftTo;
            }
            if (host.opened && !host.keyboardSelection && !host.demoFrozen)
                host.moveTo(host.cursor);
        }
    }

    function entryIndexAtPoint(point) {
        const local = ring.mapFromItem(host, point.x, point.y);
        return ring.entryIndexForPoint(local.x, local.y);
    }

    onShiftChanged: {
        if (opened && !keyboardSelection && !demoFrozen) hot = entryIndexAtPoint(cursor);
    }

    function openRing() {
        if (ringName==="library") refreshLocal()
        if (!pinned && ringName === "object" && !objectsSelected) {
            host.taps = 0;
            host.held = false;
            host.lastTap = 0;
            objectRejected();
            return;
        }
        keyboardSelection = false;
        opened = true;
        hot = -1;
        shift = 0;
        shiftTo = 0;
        if (ringName === "library") {
            subject = subject || "常用";
        }
    }

    signal objectRejected()

    function togglePinned(name, point) {
        if (pinned && ringName === name) {
            cancel();
            return;
        }
        const center = pinned ? Qt.point(ringOrigin.x + ringSize / 2, ringOrigin.y + ringSize / 2) : point;
        cancel();
        ringName = name;
        anchor = center;
        pinned = true;
        openRing();
    }

    function closeRing() {
        clearSubmenu();
        opened = false;
        pinned = false;
        pinnedKeyDown = false;
        draggingCenter = false;
        shiftAnim.stop();
        hot = -1;
        holdTimer.stop();
    }

    function cancel() {
        closeRing();
        taps = 0;
        lastTap = 0;
        held = false;
    }

    function beginPress() {
        if (inputActive)
            return;
        if (pinned) {
            pinnedKeyStarted = Date.now();
            pinnedKeyDown = true;
            return;
        }
        if (busy)
            return;
        anchor = cursor;
        held = true;
        if (opened)
            closeRing();
        const now = Date.now();
        if (now - lastTap > tapWindowMs)
            taps = 0;
        const names = ["main", "library", "object"];
        ringName = names[Math.min(taps, 2)];
        holdTimer.restart();
    }

    function endPress() {
        if (pinned) {
            const tapped = pinnedKeyDown && Date.now() - pinnedKeyStarted < holdMs;
            const choice = pinnedKeyDown && subMenu ? subIndex : -1;
            pinnedKeyDown = false;
            if (choice >= 0)
                selectSubtool(choice);
            else if (tapped && !subMenu)
                cancel();
            return;
        }
        if (!held)
            return;
        held = false;
        holdTimer.stop();
        if (!opened) {
            taps = Math.min(2, taps + 1);
            lastTap = Date.now();
            return;
        }
        const entry = hot >= 0 ? entries[hot] : null;
        const name = ringName;
        const choice = subMenu ? subIndex : -1;
        const selectParent = !subMenu && entry && entry.action !== subAction;
        taps = 0;
        lastTap = 0;
        if (choice >= 0) {
            selectSubtool(choice);
            return;
        }
        closeRing();
        if (selectParent)
            execute(name, entry);
    }

    function execute(name, entry) {
        if (name === "object" && !objectsSelected) {
            objectRejected();
            return;
        }
        if (!entry || entry.reason) return;
        if (entry.action === subAction)
            openSubmenu();
        else if (name === "object")
            objectRequested(entry.action);
        else if (entry.action.startsWith("local:")) localRequested(entry.action.slice(6));
        else if (entry.action.startsWith("add:"))
            componentRequested(entry.action.slice(4));
        else
            toolPicked(entry.action);
    }

    function moveTo(point) {
        cursor = point;
        if (!opened || demoFrozen || draggingCenter)
            return;
        keyboardSelection = false;
        subKeyboard = false;
        if (subMenu && subHit(point,true) >= 0) {
            subIndex = subHit(point);
            return;
        }
        if (subMenu) clearSubmenu();
        hot = entryIndexAtPoint(point);
        if (hot >= 0 && hot === subEntryIndex && !shifting)
            openSubmenu();
    }

    function wheel(delta) {
        if (!opened || !canRotate || delta === 0)
            return;
        const pending = Math.max(-8, Math.min(8, shiftTo - Math.round(shift) + Math.sign(delta)));
        shiftTo = Math.round(shift) + pending;
        shiftAnim.stop();
        keyboardSelection = false;
        shiftAnim.from = shift;
        shiftAnim.to = shiftTo;
        shiftAnim.start();
    }

    function digit(index) {
        if (!opened)
            return;
        const count = entries.length;
        if (count === 0)
            return;
        const slotCount = Math.min(8, count);
        if (index < 0 || index >= slotCount)
            return;
        shiftAnim.stop();
        shift = Math.round(shift);
        shiftTo = shift;
        keyboardSelection = true;
        const point = ring.pointAt(index * ring.step, Theme.ringIconRadius);
        hot = ring.entryIndexForPoint(point.x, point.y);
        if (hot >= 0 && hot === subEntryIndex)
            openSubmenu();
    }

    function cycleSubject(backwards) {
        if (!opened || ringName !== "library")
            return;
        const list = subjects;
        let index = list.indexOf(subject);
        if (index < 0)
            index = 0;
        index = (index + (backwards ? list.length - 1 : 1)) % list.length;
        pickSubject(list[index]);
    }

    function pickSubject(name) {
        if (ringName !== "library")
            return;
        shiftAnim.stop();
        clearSubmenu();
        subject = name;
        shift = 0;
        shiftTo = 0;
        hot = -1;
        keyboardSelection = false;
    }

    // ---- 视觉 ----
    Item {
        id: overlay
        anchors.fill: parent
        visible: host.opened
        z: 100

        MouseArea {
            anchors.fill: parent
            z: 10
            visible: !host.pinned || host.subMenu
            hoverEnabled: true
            acceptedButtons: Qt.AllButtons
            cursorShape: host.subIndex >= 0 ? Qt.PointingHandCursor : Qt.ArrowCursor
            onPositionChanged: mouse => host.moveTo(Qt.point(mouse.x,mouse.y))
            onEntered: host.moveTo(Qt.point(mouseX,mouseY))
            onExited: {
                if (!host.demoFrozen && !host.subKeyboard) host.clearSubmenu();
            }
            onClicked: mouse => {
                if (!host.subMenu || mouse.button !== Qt.LeftButton) return;
                const point = Qt.point(mouse.x,mouse.y);
                if (host.pinned) host.selectSubtool(host.subHit(point));
            }
            onWheel: wheel => {
                if (!host.subMenu) host.wheel(wheel.angleDelta.y || wheel.pixelDelta.y);
                wheel.accepted = true;
            }
        }

        SubjectBar {
            id: subjectBar
            // The temporary ring's pointer-capture layer must not cover the tabs.
            z: 11
            visible: host.ringName === "library"
            width: host.ringSize
            x: host.ringOrigin.x
            y: host.ringOrigin.y - 48
            subjects: host.subjects
            current: host.subject
            onPicked: function (name) { host.pickSubject(name) }
        }

        Item {
            id: ringWrapper
            width: host.ringSize
            height: host.ringSize
            x: host.ringOrigin.x
            y: host.ringOrigin.y

            Ring {
                id: ring
                width: 330
                height: 330
                scale: host.ringSize / 330
                transformOrigin: Item.TopLeft
                scrollable: host.canRotate
                entries: host.entries
                shift: host.shift
                hot: host.hot
                ringName: {
                    if (host.ringName === "main") return "操作环";
                    if (host.ringName === "object") return "对象环";
                    return "元件环";
                }
                pinned: host.pinned
                commandsEnabled: host.ringName !== "object" || host.objectsSelected
                actionHint: host.subMenu ? (host.subAction==="cut" ? "选择切割方式" : "选择绘制方式") : ""
                centerHint: host.pinned ? "长按拖动" : "松开取消"
            }

            Item {
                visible: host.subMenu
                width: 330
                height: 330
                scale: host.scaleFactor
                transformOrigin: Item.TopLeft
                Repeater {
                    model: host.subChoices
                    delegate: Item {
                        required property int index
                        required property var modelData
                        readonly property point iconPosition: ring.pointAt((host.subBoundary(index)+host.subBoundary(index+1))/2,190)
                        readonly property bool highlighted: host.subIndex === index
                        Accessible.name: modelData.name
                        Accessible.role: Accessible.Button
                        Accessible.onPressAction: host.selectSubtool(index)
                        Shape {
                            width: 330; height: 330
                            preferredRendererType: Shape.CurveRenderer
                            ShapePath {
                                fillColor: highlighted ? Theme.sectorHot : Theme.sector
                                strokeColor: Theme.ringGuide
                                strokeWidth: highlighted ? 1.5 : -1
                                PathSvg { path: ring.roundedSector(host.subBoundary(index)+.014,host.subBoundary(index+1)-.014,host.subInner,host.subOuter) }
                            }
                        }
                        Shape {
                            x: iconPosition.x-14; y: iconPosition.y-9
                            width: 28; height: 24
                            preferredRendererType: Shape.CurveRenderer
                            ShapePath {
                                fillColor: "transparent"; strokeColor: Theme.curveGuide; strokeWidth: 1
                                strokeStyle: ShapePath.DashLine; dashPattern: [2,2]
                                PathSvg { path: modelData.guide }
                            }
                            ShapePath {
                                fillColor: "transparent"; strokeColor: Theme.helpChipInk; strokeWidth: 1.5
                                capStyle: ShapePath.RoundCap; joinStyle: ShapePath.RoundJoin
                                PathSvg { path: modelData.ink }
                            }
                        }
                        Controls.ToolTip {
                            id: subTip
                            parent: host
                            padding: 8
                            font.family: Theme.sans
                            font.pixelSize: 12
                            contentItem: Column {
                                spacing: 3
                                Text {
                                    text: modelData.name
                                    color: Theme.surface
                                    font.family: subTip.font.family
                                    font.pixelSize: subTip.font.pixelSize
                                    font.weight: Font.DemiBold
                                }
                                Text {
                                    text: modelData.description
                                    color: Theme.ringCenterSub
                                    font: subTip.font
                                }
                            }
                            background: Rectangle { radius: 8; color: Theme.inkToolbar }
                            visible: host.subMenu && highlighted
                            delay: host.subKeyboard ? 0 : 400
                            text: modelData.name
                            x: {
                                if (host.subAction==="cut") {
                                    const left=host.ringOrigin.x-(host.subOuter-165)*host.scaleFactor-width-10
                                    return left>=8 ? left : host.ringOrigin.x+host.ringSize+10
                                }
                                return Math.max(8,Math.min(host.width-width-8,host.ringOrigin.x+iconPosition.x*host.scaleFactor+22))
                            }
                            y: Math.max(8,host.ringOrigin.y+iconPosition.y*host.scaleFactor-height-10)
                        }
                    }
                }
            }

            MouseArea {
                id: pinnedPointer
                objectName: "pinnedRingPointer"
                anchors.fill: parent
                enabled: host.pinned
                hoverEnabled: enabled
                acceptedButtons: Qt.LeftButton
                pressAndHoldInterval: host.holdMs
                containmentMask: QtObject {
                    function contains(point: point): bool {
                        const half = host.ringSize / 2;
                        return Math.hypot(point.x - half, point.y - half) <= Theme.ringOuter * host.scaleFactor;
                    }
                }
                property bool startingAtCenter: false
                property point pressPoint
                cursorShape: host.draggingCenter ? Qt.ClosedHandCursor
                                                 : host.hot >= 0 ? Qt.PointingHandCursor : Qt.ArrowCursor

                function movePoint(mouse) {
                    return mapToItem(host, mouse.x, mouse.y);
                }

                onPressed: function(mouse) {
                    const half = host.ringSize / 2;
                    startingAtCenter = Math.hypot(mouse.x - half, mouse.y - half) <= 47 * host.scaleFactor;
                    pressPoint = movePoint(mouse);
                    host.moveTo(pressPoint);
                }
                onPressAndHold: function(mouse) {
                    if (!startingAtCenter)
                        return;
                    const half = host.ringSize / 2;
                    host.dragOffset = Qt.point(host.ringOrigin.x + half - pressPoint.x,
                                               host.ringOrigin.y + half - pressPoint.y);
                    host.draggingCenter = true;
                    host.hot = -1;
                }
                onPositionChanged: function(mouse) {
                    const point = movePoint(mouse);
                    if (host.draggingCenter) {
                        host.anchor = Qt.point(point.x + host.dragOffset.x, point.y + host.dragOffset.y);
                        host.cursor = point;
                    } else {
                        if (pressed && Math.hypot(point.x - pressPoint.x, point.y - pressPoint.y) > Qt.styleHints.startDragDistance)
                            startingAtCenter = false;
                        host.moveTo(point);
                    }
                }
                onReleased: function(mouse) {
                    const wasDragging = host.draggingCenter;
                    host.draggingCenter = false;
                    host.moveTo(movePoint(mouse));
                    const index = host.hot;
                    if (!wasDragging && !startingAtCenter && index >= 0 &&
                            Math.hypot(host.cursor.x - pressPoint.x, host.cursor.y - pressPoint.y) <= Qt.styleHints.startDragDistance)
                        host.execute(host.ringName, host.entries[index]);
                }
                onCanceled: {
                    host.draggingCenter = false;
                    host.hot = -1;
                }
                onExited: if (!host.draggingCenter && !host.subMenu) host.hot = -1
                onWheel: function(wheel) { host.wheel(wheel.angleDelta.y || wheel.pixelDelta.y) }
            }
        }
    }
}
