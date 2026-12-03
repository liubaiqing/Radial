import QtQuick

// R 键三环：状态机 + 环定位 + 转鼓滚动 + 学科切换（规范 §5 §6）
Item {
    id: host
    anchors.fill: parent

    property QtObject backend
    property bool objectsSelected: false
    property bool busy: false                 // 拖动或未完成的多点路径期间不启动手势
    property bool inputActive: false          // 输入框/输入法组合期间不启动手势
    property bool demoFrozen: false           // 离屏截图时锁住热区，避免鼠标悬停覆盖

    property int holdMs: Theme.holdMs
    property int tapWindowMs: Theme.tapWindowMs
    property real ringSize: Theme.ringDiameter

    readonly property string activeRing: opened ? ringName : ""

    signal toolPicked(string tool)
    signal objectRequested(string action)
    signal componentRequested(string symbol)

    // ---- 内部状态 ----
    property bool opened: false
    property string ringName: "main"
    property int taps: 0
    property real lastTap: 0
    property bool held: false
    property point anchor: Qt.point(0, 0)
    property point cursor: Qt.point(0, 0)
    property int hot: -1
    property real shift: 0
    property real shiftFrom: 0
    property real shiftTo: 0
    property bool shifting: false
    property string subject: "常用"

    readonly property var subjects: backend ? ["常用"].concat(backend.subjectOrder()) : ["常用"]

    readonly property var mainEntries: [
        { label: "选择", icon: "mouse-pointer-2", action: "select" },
        { label: "曲线", icon: "spline", action: "curve" },
        { label: "矩形", icon: "square", action: "rect" },
        { label: "箭头", icon: "move-up-right", action: "arrow" },
        { label: "文字", icon: "type", action: "text" },
        { label: "切割", icon: "scissors", action: "cut" },
        { label: "椭圆", icon: "circle", action: "ellipse" },
        { label: "折线", icon: "pen-tool", action: "pen" }
    ]

    readonly property var objectEntries: [
        { label: "置于顶层", icon: "bring-to-front", action: "front" },
        { label: "上移一层", icon: "layers-2", action: "up" },
        { label: "左对齐", icon: "align-start-vertical", action: "left" },
        { label: "水平居中", icon: "align-center-vertical", action: "center" },
        { label: "置于底层", icon: "send-to-back", action: "back" },
        { label: "下移一层", icon: "layers", action: "down" },
        { label: "复制", icon: "copy", action: "copy" },
        { label: "水平翻转", icon: "flip-horizontal-2", action: "flip" }
    ]

    readonly property var libraryEntries: {
        const list = [];
        if (!backend)
            return list;
        const names = subject === "常用" ? backend.commonComponents()
                                         : (backend.componentCatalog()[subject] || []);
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

    readonly property real scaleFactor: ringSize / 330
    readonly property point ringOrigin: {
        const half = ringSize / 2;
        const topPad = ringName === "library" ? 58 : 8;
        // 环固定在按下 R 时的位置，指针移动只切热区，不拖动环
        let x = anchor.x;
        let y = anchor.y;
        x = Math.max(half + 8, Math.min(host.width - half - 8, x));
        y = Math.max(half + topPad, Math.min(host.height - half - 8, y));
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
        onStopped: {
            host.shifting = false;
            host.shift = host.shiftTo;
        }
    }

    function entryIndexAtPoint(point) {
        const local = Qt.point((point.x - ringOrigin.x) / scaleFactor,
                               (point.y - ringOrigin.y) / scaleFactor);
        return ring.entryIndexForPoint(local.x, local.y);
    }

    function openRing() {
        if (ringName === "object" && !objectsSelected) {
            host.taps = 0;
            host.held = false;
            host.lastTap = 0;
            objectRejected();
            return;
        }
        opened = true;
        hot = -1;
        shift = 0;
        shiftTo = 0;
        shifting = false;
        if (ringName === "library") {
            subject = subject || "常用";
        }
    }

    signal objectRejected()

    function closeRing() {
        opened = false;
        hot = -1;
        holdTimer.stop();
    }

    function cancel() {
        holdTimer.stop();
        opened = false;
        hot = -1;
        taps = 0;
        lastTap = 0;
        held = false;
        shifting = false;
    }

    function beginPress() {
        if (busy || inputActive)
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
        if (!held)
            return;
        held = false;
        holdTimer.stop();
        if (!opened) {
            if (Date.now() - (lastTap || Date.now()) <= tapWindowMs || lastTap === 0)
                taps = Math.min(2, taps + 1);
            lastTap = Date.now();
            return;
        }
        const entry = hot >= 0 ? entries[hot] : null;
        const name = ringName;
        closeRing();
        taps = 0;
        lastTap = 0;
        if (!entry)
            return;
        if (name === "main")
            toolPicked(entry.action);
        else if (name === "object")
            objectRequested(entry.action);
        else
            componentRequested(entry.action.replace("add:", ""));
    }

    function moveTo(point) {
        cursor = point;
        if (!opened || demoFrozen)
            return;
        hot = entryIndexAtPoint(point);
    }

    function wheel(delta) {
        if (!opened || ringName !== "library" || libraryEntries.length === 0)
            return;
        if (shifting)
            return;
        const direction = delta > 0 ? 1 : -1;
        shiftFrom = shift;
        shiftTo = shift + direction;
        shifting = true;
        shiftAnim.from = shiftFrom;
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
        hot = ((index + Math.round(shift)) % count + count) % count;
    }

    function cycleSubject(backwards) {
        if (!opened || ringName !== "library")
            return;
        const list = subjects;
        let index = list.indexOf(subject);
        if (index < 0)
            index = 0;
        index = (index + (backwards ? list.length - 1 : 1)) % list.length;
        subject = list[index];
        shift = 0;
        shiftTo = 0;
        hot = -1;
    }

    function pickSubject(name) {
        if (ringName !== "library")
            return;
        subject = name;
        shift = 0;
        shiftTo = 0;
        hot = -1;
    }

    // ---- 视觉 ----
    Item {
        id: overlay
        anchors.fill: parent
        visible: host.opened
        z: 100

        Rectangle {
            anchors.fill: parent
            color: "transparent"
            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                acceptedButtons: Qt.NoButton
                onPositionChanged: function (mouse) { host.moveTo(Qt.point(mouse.x, mouse.y)) }
                onWheel: function (wheel) { host.wheel(wheel.angleDelta.y) }
            }
        }

        SubjectBar {
            id: subjectBar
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
                entries: host.entries
                shift: host.shift
                hot: host.hot
                ringName: {
                    if (host.ringName === "main") return "操作环";
                    if (host.ringName === "object") return "对象环";
                    return "元件环";
                }
                centerHint: "松开取消"
            }
        }
    }
}
