function runSelfTest(window,editor,ringHost) {
    const results = [];
    function check(name, ok, detail) {
        results.push({ name: name, ok: !!ok, detail: detail === undefined ? "" : String(detail) });
    }

    check("操作环只保留选择、文字、切割",
          ringHost.mainEntries.map(entry => entry ? entry.action : "").join("/") === "select////text/cut//");
    check("对象环 8 项", ringHost.objectEntries.length === 8, ringHost.objectEntries.length);
    check("元件环常用仅显示五种绘图工具",
          ringHost.commonTools.map(entry => entry.action).join("/") === "pen/curve/line/arrow/ellipse");
    check("元件分类 11 组", editor.subjectOrder().length === 11, editor.subjectOrder().length);

    // 长按 → 操作环 → 数字选扇区 → 执行
    ringHost.cancel();
    window.currentTool = "select";
    ringHost.beginPress();
    ringHost.openRing();
    check("长按开操作环", ringHost.opened && ringHost.ringName === "main", ringHost.ringName);
    ringHost.digit(3);
    ringHost.endPress();
    check("操作环空扇区不执行命令", ringHost.hot === -1 && window.currentTool === "select");

    for (const index of [0,1]) {
        ringHost.cancel();
        ringHost.beginPress();
        ringHost.openRing();
        const center=window.ringCenterProbe;
        const offset=106*ringHost.scaleFactor/Math.sqrt(2);
        ringHost.moveTo(Qt.point(center.x-offset,center.y+offset));
        check("悬停切割显示两种切法",ringHost.subMenu && ringHost.subChoices.length===2);
        ringHost.moveTo(window.subChoicePoint(index));
        ringHost.endPress();
        check("松开 R 选择切法 "+index,window.currentTool===(index===0?"cutBordered":"cut") && !ringHost.opened);
    }
    window.currentTool="select";
    function openCommon() {
        ringHost.cancel();
        ringHost.beginPress();
        ringHost.endPress();
        ringHost.beginPress();
        ringHost.openRing();
        ringHost.pickSubject("常用");
    }
    function commonPoint(index, radius) {
        const center = window.ringCenterProbe;
        const angle = index * 2 * Math.PI / ringHost.commonTools.length;
        const distance = radius * ringHost.scaleFactor;
        return Qt.point(center.x + distance*Math.sin(angle), center.y - distance*Math.cos(angle));
    }
    for (const index of [0, 2, 3, 4]) {
        openCommon();
        ringHost.digit(index);
        ringHost.endPress();
        check("常用工具唤起 " + ringHost.commonTools[index].label,
              window.currentTool === ringHost.commonTools[index].action);
    }
    openCommon();
    ringHost.moveTo(commonPoint(1, 106));
    check("悬停曲线即展开二级轮盘",ringHost.subMenu && ringHost.subIndex === -1);
    ringHost.moveTo(commonPoint(1, 164));
    check("两级扇区的间隙保持展开",ringHost.subMenu && ringHost.subIndex === -1);
    ringHost.moveTo(window.subChoicePoint(1));
    ringHost.endPress();
    check("松开 R 选中悬停的三次贝塞尔",window.currentTool === "cubic" && !ringHost.opened);
    openCommon();
    ringHost.moveTo(commonPoint(1, 106));
    ringHost.moveTo(commonPoint(2, 106));
    check("离开曲线时收起二级轮盘",!ringHost.subMenu);
    ringHost.endPress();
    check("离开曲线后松键仍可选择主扇区",window.currentTool === "line");
    ringHost.togglePinned("library",Qt.point(350,350));
    ringHost.pickSubject("常用");
    ringHost.execute("library",ringHost.commonTools[1]);
    ringHost.selectSubtool(3);
    check("固定元件环选曲线后保持展开",window.currentTool === "arc" && ringHost.pinned && !ringHost.subMenu);

    // 轻点一次再长按 → 元件环
    ringHost.cancel();
    ringHost.beginPress();
    ringHost.endPress();
    ringHost.beginPress();
    ringHost.openRing();
    check("轻点后进元件环", ringHost.opened && ringHost.ringName === "library", ringHost.ringName);
    ringHost.cancel();

    // 连点两次再长按 → 对象环（需选区）
    editor.command({ op: "new" });
    const rect = editor.command({ op: "add", type: "rect", x: 100, y: 100, w: 200, h: 160 });
    editor.command({op:"add",type:"ellipse",x:20,y:20,w:30,h:30})
    editor.command({ op: "select", ids: [rect.id] });
    ringHost.cancel();
    ringHost.beginPress(); ringHost.endPress();
    ringHost.beginPress(); ringHost.endPress();
    ringHost.beginPress(); ringHost.openRing();
    check("两次轻点进对象环", ringHost.opened && ringHost.ringName === "object", ringHost.ringName);
    ringHost.digit(0);
    ringHost.endPress();
    check("对象环置顶可用", editor.command({op:"list"}).items.slice(-1)[0].id === rect.id, "");

    // 转鼓：滚一格产生 ±1 位移
    ringHost.ringName = "library";
    ringHost.subject = "化学";
    ringHost.openRing();
    ringHost.shift = 0; ringHost.shiftTo = 0;
    ringHost.wheel(-120);
    check("转鼓滚动产生位移", Math.abs(ringHost.shiftTo) >= 1, ringHost.shiftTo);

    // 环位置必须固定在按下点，指针移动只改热区
    ringHost.cancel();
    ringHost.cursor = Qt.point(420, 320);
    ringHost.beginPress();
    ringHost.openRing();
    const originBefore = ringHost.ringOrigin;
    ringHost.moveTo(Qt.point(420, 210));
    const originAfter = ringHost.ringOrigin;
    check("环固定在按下点不随指针移动",
          originBefore.x === originAfter.x && originBefore.y === originAfter.y,
          originBefore.x + "," + originBefore.y + " -> " + originAfter.x + "," + originAfter.y);
    check("正上方命中选择", ringHost.hot === 0, ringHost.hot);
    const directions = [[0,-1],[1,-1],[1,0],[1,1],[0,1],[-1,1],[-1,0],[-1,-1]];
    for (const kind of ["main","object","library"]) {
        ringHost.ringName = kind;
        if (kind === "library") { ringHost.pickSubject("物理"); ringHost.shift = 3; }
        const center = Qt.point(ringHost.ringOrigin.x + ringHost.ringSize/2, ringHost.ringOrigin.y + ringHost.ringSize/2);
        for (let i=0; i<8; ++i) {
            const p = directions[i];
            ringHost.moveTo(Qt.point(center.x+p[0]*100, center.y+p[1]*100));
            const expected = kind === "library" ? [3,4,8,9,10,0,1,2][i] : kind === "main" && !ringHost.mainEntries[i] ? -1 : i;
            check(kind+" 方位 "+(i+1),ringHost.hot === expected,ringHost.hot);
        }
        const boundary = Math.PI / 8;
        ringHost.moveTo(Qt.point(center.x + 115 * Math.sin(boundary), center.y - 115 * Math.cos(boundary)));
        check(kind+" 扇区间隙不命中", ringHost.hot === -1, ringHost.hot);
        ringHost.moveTo(center);
        check(kind+" 环心取消", ringHost.hot === -1, ringHost.hot);
    }
    ringHost.cancel();
    ringHost.cancel();

    // Halfway through one step the gate separates two different entries.
    ringHost.ringName = "library";
    ringHost.pickSubject("物理");
    ringHost.openRing();
    ringHost.shift = 0.5;
    const gateCenter = window.ringCenterProbe;
    const nearGate = (angle) => Qt.point(gateCenter.x + 115*Math.sin(angle), gateCenter.y - 115*Math.cos(angle));
    ringHost.moveTo(nearGate(9*Math.PI/8 - 0.08));
    const incoming = ringHost.hot;
    ringHost.moveTo(nearGate(9*Math.PI/8));
    check("滚动中的出入口间隙不命中", ringHost.hot === -1, ringHost.hot);
    ringHost.moveTo(nearGate(0));
    check("移动中的扇区间隙不命中", ringHost.hot === -1, ringHost.hot);
    ringHost.moveTo(nearGate(9*Math.PI/8 + 0.08));
    check("出入口两侧对应进出元件", incoming === 8 && ringHost.hot === 5, incoming + "/" + ringHost.hot);
    ringHost.shift = -0.5;
    ringHost.moveTo(nearGate(9*Math.PI/8 + 0.08));
    check("反向滚动跨过出入口", ringHost.hot === ringHost.entries.length - 1, ringHost.hot);
    ringHost.cancel();

    ringHost.ringName = "main";
    ringHost.openRing();
    ringHost.wheel(120);
    check("操作环空位保持固定", ringHost.shiftTo === 0 && ringHost.scrollProgress === 0);
    ringHost.cancel();

    for (const kind of ["object", "library"]) {
        ringHost.ringName = kind;
        if (kind === "library") ringHost.pickSubject("物理");
        ringHost.openRing();
        ringHost.wheel(120);
        check(kind + " 滚轮推动轮盘", ringHost.shiftTo === 1, ringHost.shiftTo);
        ringHost.shift = 1.5;
        const count = ringHost.entries.length;
        check(kind + " 进度随滚动连续变化", Math.abs(ringHost.scrollProgress - 1.5 / count) < 0.0001, ringHost.scrollProgress);
        const top = window.ringCenterProbe;
        ringHost.shift = 1;
        ringHost.moveTo(Qt.point(top.x, top.y - 100));
        check(kind + " 转动后上方命中编号 02", ringHost.hot === 1, ringHost.hot);
        ringHost.shift = count;
        check(kind + " 循环回起点时清空进度", ringHost.scrollProgress === 0, ringHost.scrollProgress);
        ringHost.cancel();
    }

    // 切割
    editor.command({ op: "new" });
    const box = editor.command({ op: "add", type: "rect", x: 100, y: 100, w: 200, h: 160 });
    editor.command({ op: "select", ids: [box.id] });
    const cut = editor.command({ op: "cut", x1: 200, y1: 60, x2: 200, y2: 320 });
    check("切割成两半", cut.ok && editor.itemCount === 2, editor.itemCount);

    // 编组 / 取消编组
    const ids = [];
    const all = editor.command({ op: "list" }).items || [];
    for (let i = 0; i < all.length; ++i) ids.push(all[i].id);
    editor.command({ op: "select", ids: ids });
    check("编组成功", editor.command({ op: "group" }).ok, "");
    check("取消编组成功", editor.command({ op: "ungroup" }).ok, "");

    editor.addBoard()
    check("新增独立画板", editor.boardCount===2 && editor.activeBoard===1 && editor.itemCount===0, "")
    editor.command({op:"add",type:"rect",x:-120,y:-80,w:40,h:30})
    editor.switchBoard(0)
    check("画板切换保留各自图形", editor.itemCount===2, "")
    check("四个领域",ringHost.subjects.join("/") === "常用/物理/数学/化学","")
    editor.command({op:"select",ids:ids})
    editor.command({op:"clipCopy"})
    editor.command({op:"clipPaste"})
    check("粘贴多选",editor.itemCount===4,"")
    editor.undo()
    check("撤销保留其他画板",editor.itemCount===2 && editor.boardCount===2,"")
    check("工程保存",editor.saveFile(editor.draftUrl()) && !editor.dirty(),"")
    check("工程重开",editor.openFile(editor.draftUrl()) && editor.itemCount===2 && editor.boardCount===2,"")
    editor.switchBoard(1)
    check("负坐标图形跨画板保存",editor.itemCount===1 && editor.contentBounds().x < -100 && !editor.dirty(),"")
    editor.switchBoard(0)
    const dir = editor.draftFolder() + "/";
    const formats = ["svg", "pdf", "png", "jpg"];
    for (let i = 0; i < formats.length; ++i) {
        const path = dir + "selftest." + formats[i];
        const ok = editor.command({ op: "export", path: path, scope: "content", dpi: 96 }).ok;
        check("导出 " + formats[i].toUpperCase(), ok, path);
    }

    editor.command({ op: "new" });
    return results;
}
