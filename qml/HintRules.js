.pragma library

// Return one [scenario, key/status, instruction] tuple. No commands run here.
function hover(h,item) {
    if (!item || !item.visible || !item.enabled) return null
    const name=item.objectName || "", app=h.app, p=h.settingsSource
    const direct={
        saveLocalComponent:["H278","本机元件","跨工程取用 · 放置后可独立编辑"],
        "ringSubject-我的":["H279","我的元件","选取已保存在本机的图形"],
        cornerRadius:["H295","圆角半径","最大为短边的一半 · 设为 0 恢复直角"],
        lineHeight:["H296","行距","调整多行文字的行距倍数"],
        fillOpacity:["H297","填充不透明度","设为 0 保留填充色，不改变描边"],
        "frame-w":["H298","联合宽度","锁定比例后同步调整高度"],
        "frame-h":["H299","联合高度","锁定比例后同步调整宽度"],
        arrayEven:["H300","均分整圈","按含原件的总数计算相邻角度"],
        arrayPickCenter:["H301","旋转中心","点击画布指定中心"],
        contextArray:["H280","重复排列","总数含原件 · 设为 1 只变换原件"],
        contextBooleanMenuEntry:["H283","形状运算","选择未编组、未裁切的闭合轮廓"],
        "boolean-union":["H284","联集","保留所有图形覆盖的区域"],
        "boolean-intersect":["H285","交集","只保留所有图形共同覆盖的区域"],
        "boolean-subtract":["H286","差集","从底层轮廓减去上层覆盖的区域"],
        "boolean-xor":["H287","排除","保留被奇数个图形覆盖的区域"],
        "boolean-divide":["H288","分割","选择两个轮廓 · 分离重叠与独有区域"],
        contextBringToFront:["H154","置于顶层","把选中图形移到同层级最前方"],
        contextAlignBottom:["H268","底端对齐","沿选区底边对齐图形"],
        contextExportSelection:["H222","导出选区","仅导出所选对象 · PNG 可保留透明背景"],
        layerContextGroup:["H269",app.shortcutLabel("group") || "编组","把多选图层合成一个可展开的组"],
        layerContextUngroup:["H270",app.shortcutLabel("ungroup") || "解组","拆开分组并保留其中的图形"],
        layerContextDelete:["H271","删除","删除组会一并移除组内图形"],
        cursorFollow:["H272","方向跟随","剪刀与端点指针随拖动方向转动"],
        cursorBadges:["H273","操作角标","隐藏角标仍可加选、减选与方向锁定"],
        snapMarkers:["H274","吸附标记","只切换落点标记 · 不改变吸附"],
        exportNamingChoice:["H275","文件名","设置导出时默认使用的命名方式"],
        toggleInspector:["H014","单击","展开或收起侧栏 · 选中图形也可打开"],
        fitWindow:["H010",app.shortcutLabel("fit"),"缩放并居中显示当前画板内容"],
        centerOrigin:["H012","单击","返回画布原点 · 保持当前缩放"],
        toggleGrid:["H256",p.showGrid?"隐藏网格":"显示网格","间距 "+p.gridStep+" px · 不改变吸附"],
        toggleSnap:["H188",p.snap?"关闭吸附":"开启吸附","设置中可选择目标与容差"],
        toggleGuides:["H189",p.guides?"隐藏":"显示","智能参考线独立于吸附开关"],
        coarseMode:["H051","通用粗调","选中整件图形 · Tab 切换模式"],
        fineMode:["H052","分段微调","单独调整边、节点和切线柄"],
        "inspectorTab-layers":["H168","图层","双击名称改名 · 多选后右键编组"],
        "inspectorTab-style":["H117","属性","修改当前选择 · 长按数值上下拖动"],
        projectTitle:["H204","双击","原位修改工程名 · 文件路径不变"],
        boardSwitcher:["H257","切换画板","未完成路径保留在原画板"],
        addBoardButton:["H216","新建画板","当前路径会暂停，切回即可继续"],
        deleteBoardButton:["H217","删除画板","确认后移除此画板及其中的图形"],
        deleteProjectButton:["H213","删除工程","先核对工程名称和路径再确认"],
        exportButton:["H219","导出","按内容、选区或自定范围导出"],
        toggleLayerGroups:["H182","单击","展开或折叠所有组"],
        toggleLayerLocks:["H183","单击","锁定或解锁全部图层"],
        toggleLayerVisibility:["H184","单击","显示或隐藏全部图层"],
        propertyStrokeSelector:["H129","描边","分别设置线头、线体与线尾"],
        strokeWidthSlider:["H134","拖动","实时预览线宽 · 松开确认"],
        propertyStrokeColor:["H138","单击","修改描边颜色和不透明度"],
        polygonSidesProperty:["H126","边数","输入 3 至 256 之间的整数"],
        cursorReset:["H255","恢复默认","仅重置指针与反馈设置"],
        liveParameters:["H258","实时参数","关闭读数后仍能直接键入尺寸"],
        cursorContrast:["H254","高对比度","保留黑白指针轮廓"],
        "ringStatus-main":["H020","长按 R","打开操作环 · 单击胶囊固定"],
        "ringStatus-library":["H021","点 R 再长按","打开元件环 · 单击胶囊固定"],
        "ringStatus-object":["H022","点两次再长按","选中图形后使用对象环"]
    }
    if(direct[name]) return direct[name]
    if(name.startsWith("shortcut-")) return ["H244","单击录入","按新组合键 · Esc 取消"]
    if(name.startsWith("projectRecent-")) return ["H276","最近工程","打开前先处理当前工程的未保存内容"]
    if(name.startsWith("layerName-")) return ["H172","双击","修改名称 · 拖动调整层序"]
    if(name.startsWith("layerRow-")) return ["H169","图层","Ctrl 多选 · Shift 连选 · 右键管理"]
    if(name.startsWith("layerEye-")) return ["H179","单击","切换显示 · 隐藏层不导出"]
    if(name.startsWith("layerLock-")) return ["H180","单击","切换锁定 · 锁定后仍可见"]
    if(name.startsWith("layerFold-")) return ["H174","单击","展开或折叠当前组"]
    if(name.startsWith("boardChoice-")) return direct.boardSwitcher
    if(name.startsWith("theme-")) return ["H259","外观","界面与指针跟随主题 · 画布保持白色"]
    if(name.startsWith("cursorSize")) return ["H252","指针大小","改变显示尺寸 · 落点不变"]
    if(item.scrubEnabled===true) return ["H121","长按拖动","上拖增大，下拖减小 · 单击输入"]
    if(item.shortcut && item.text) return ["menu",item.shortcut,item.text]
    if(item.tip) return ["control","单击",item.tip]
    return null
}

function resolve(h) {
    const a=h.app, b=h.board, r=h.ring, doc=h.document, p=h.settingsSource
    const t=a.currentTool, n=a.pathCount, values=h.reading
    const over=hover(h,h.hovered)
    if(h.fileDialog) return null
    if(a.savingLocal || a.arrayOpen) {
        if(a.showHint && /同名|请输入|超出|无法|失败|无效|请指定|最多|正忙|错误/.test(a.showHint))
            return ["result","",a.showHint]
        if(a.savingLocal) return ["H290","本机保存","取一个新名称 · 在元件环「我的」取用"]
        if (over && (over[0]==="H300" || over[0]==="H301")) return over
        return ["H291","排列预览","总数含原件 · 设为 1 只变换原件\n确认后应用 · Esc 取消"]
    }
    if(h.confirmation) return ["H260","请确认","核对操作范围 · Esc 返回"]
    if(a.showHint && /已接手|失败|错误|无效|请先|过小|无法|不允许|需要三个|请检查/.test(a.showHint))
        return ["result","",a.showHint]
    if(a.croppingExport) {
        const c=h.crop
        if(!c.ready) return ["H224","拖动","画出导出范围 · Esc 退出"]
        const size=Number(c.bounds.width.toFixed(2))+" × "+Number(c.bounds.height.toFixed(2))
        return ["H225",size,(c.hoverAction==="draw"?"框外重画":c.hoverAction==="move"?"拖动框内平移":"拖边调整范围")+" · Enter 导出 · Esc 退出"]
    }
    if(h.settingsPage.visible) {
        const page=h.settingsPage
        if(page.shortcutError) return ["H245","快捷键",page.shortcutError]
        if(page.editingShortcut) return ["H244","按新组合","Esc 取消录入"]
        if(over) return over
        return ["settings",page.categories[page.category],[
            "设置滚轮默认行为 · Ctrl 滚轮始终缩放","调整长按时间和连续点按间隔",
            "设置默认目录、文件名与格式","点击快捷键后按下新组合",
            "吸附决定落点 · 网格显示在侧边单独切换","主题只改变界面 · 不改变作品与导出",
            "调整指针与实时读数 · 不改变实际落点"][page.category]]
    }
    if(h.typing) {
        if(h.field.inputMethodComposing) return ["ime","输入法","选字完成后再确认"]
        if(h.field.objectName==="projectNameEditor") return ["H205","Enter","确认工程名 · Esc 取消"]
        if(h.layers.editingId) return ["H173","Enter","确认图层名称 · Esc 取消"]
        if(a.openPanel==="search") return h.searchEmpty?["H042","无结果","缩短关键词或换个名称"]:["H041","搜索","输入元件名称 · Esc 关闭"]
        if(a.openPanel==="text") return ["H095","编辑","完成后确认插入 · Esc 取消"]
        return ["H123","Enter","确认有效值 · 点击框外结束输入"]
    }
    if(h.numericEditing) {
        if(values.length && values[0].released) return ["H111","已保留预览", "Enter 确认"+(values.length>1?" · Tab 切换参数":"")+"\nEsc 返回自由预览"]
        if(values.length===1) return ["H105","Enter","确认"+values[0].text.split(" ")[0]+" · Esc 恢复自由预览"]
        const locked=values.some(v=>v.locked)
        return [locked?"H112":"H110",locked?"Shift + Tab":"Tab",
            (locked?"返回上项":"锁定并前进")+" · Enter 确认\nEsc 恢复自由预览"]
    }
    if(h.layers.dragId) {
        const drop=h.layers.placement
        return ["H175","拖放",({into:"松开放入组内",root:"松开移至组外",before:"松开放到上方",after:"松开放到下方"})[drop] || "拖至行边缘排序 · 拖至组内归组"]
    }
    if(h.colorOpen) return ["H142","调色","实时预览 · 应用确认 · Esc 取消"]
    if(h.strokeOpen) return over || ["H133","描边","点击预设选择样式 · 点击外部收起"]
    if(a.openPanel==="export") {
        const e=h.exportPage
        if(e.scope==="selection" && !doc.hasSelection) return ["H222","选区","请先选中需要导出的图形"]
        if(!doc.itemCount) return ["H223","空画板","绘制内容后再导出"]
        if(e.format==="jpg") return ["H232","JPG","不支持透明背景 · 需要透明时选 PNG"]
        return ["H220","导出",e.scope==="selection"?"仅导出当前选区":"可自动裁切，也可到画布框选范围"]
    }
    if(a.openPanel==="search") return h.searchEmpty?["H042","无结果","缩短关键词或换个名称"]:["H041","元件","单击取用 · Esc 退出"]
    if(a.openPanel==="text") return ["H095","文字","输入文字或公式后确认插入"]
    if(h.boardMenu) return ["H257","切换画板","未完成路径保留在原画板"]
    if(h.menuOpen) return over || ["H016","菜单","选择命令 · 单击外部收起"]
    if(a.localComponentName && (!r.opened || (r.pinned && r.hot<0 && !r.draggingCenter)))
        return ["H292","我的元件","单击放置独立副本 · 右键或 Esc 取消"]
    if(a.spaceDown || t==="hand") return ["H005",a.spaceDown?"空格":"抓手",a.spaceDown?"左键拖动画布 · 松开空格返回":"拖动画布 · "+a.shortcutLabel("select")+" 返回选择"]
    if(b.endpointDrag) return ["H064","Shift",a.shiftHeld?"仅改变长度 · 松开自由调整":"按住锁定原方向，仅调长度"]
    if(b.dragging && values.length) {
        const labels=values.map(v=>v.text.split(" ")[0]).join("、")
        return ["H103","数字键","直接输入"+labels+" · 松手前键入可保留预览"]
    }
    if(r.opened && (!r.pinned || r.hot>=0 || r.subMenu || r.draggingCenter || t==="select" && !b.dragging)) {
        if(r.draggingCenter) return ["H029","拖动","移动轮盘 · 松开定位"]
        if(r.subMenu) {
            const sub=r.subChoices[r.subIndex]
            if(r.subKeyboard) return ["H277","1–"+r.subChoices.length,
                "数字直接选取 · 方向键切换\nEnter 确认 · Esc 返回"]
            return ["H261",sub?sub.name:"移到外圈",(sub?sub.description:"选择"+(r.subAction==="cut"?"含边或无边切割":"曲线类型"))+" · "+(r.pinned?"单击使用":"松 R 使用")]
        }
        if(r.ringName==="object" && !doc.hasSelection) return ["H031","先选择","单击图形 · Shift 单击增减选区"]
        if(r.keyboardSelection) {
            const choice=r.entries[r.hot]
            if(!choice) return ["H024","空位","按其他扇区数字重新选择"]
            return [r.pinned?"H028":"H025",r.pinned?"Enter":"松开 R","确认"+(choice.label||choice.name||"所选命令")+" · Esc 取消"]
        }
        if(r.ringName==="library" && r.hot<0) return ["H032","Tab","切换学科 · Shift + Tab 返回"+(r.canRotate?" · 滚轮浏览":"")]
        if(r.pinned) return ["H027","单击扇区","长按环心拖动 · Esc 或轻点 R 收起"]
        const entry=r.entries[r.hot]
        return entry && (entry.label || entry.name) ? ["H023","松开 R","使用"+(entry.label||entry.name)+" · 回到环心松开取消"] : ["H024","移向扇区","或按 1–8 选位 · 松 R 确认\n环心松开取消"]
    }
    if(r.taps>0) return r.taps===1?["H021","再长按 R","打开元件环"]:["H022","再长按 R","打开对象环"]
    if(t==="cut" || t==="cutBordered") {
        const bordered=t==="cutBordered"
        return ["H096",bordered?"含边切割":"无边切割",a.shiftHeld?"单击增减 · 拖动追加框选":doc.hasCutTarget?
            "拖动切割 · "+(bordered?"补齐切口描边":"保留开放切口")+"\nShift 多选 · 右键退出":"直接点选或框选图形\nShift 多选 · 右键退出"]
    }
    if(a.drawingHint) return ["path",n+" 点",a.drawingHint+"\nEnter 或右键完成 · Esc 取消"]
    if(t==="place") {
        const symbol=b.pendingSymbol
        const param=({"标准圆形":"半径","标准正方形":"边长","普通长方形":"宽高"})[symbol]
        return ["H091","放置",param?"单击放置 · 拖动定"+param+"\nEnter 或右键退出":"单击放置"+symbol+" · Enter 或右键退出"]
    }
    if(["line","arrow","ellipse","rect"].includes(t))
        return ["draw",({line:"直线",arrow:"箭头",ellipse:"椭圆",rect:"矩形"})[t],"拖动绘制 · 键入数字定尺寸\nEnter 或右键退出"]
    if(t==="text" || t==="formula") return ["H094","单击","选择插入位置 · Esc 退出"]
    if(a.altHeld && !a.ctrlHeld) return ["H066","Alt",doc.hasSelection?"滚轮旋转选中图形 · 每格 15°":"选中图形后滚轮旋转"]
    if(a.ctrlHeld && a.shiftHeld && !b.fineTune) return ["H060","Ctrl + Shift","绕中心等比缩放"]
    if(a.ctrlHeld) return ["H058","Ctrl",b.fineTune?"滚轮缩放":"滚轮缩放 · 绕中心拉伸"]
    if(a.shiftHeld) return ["H059","Shift",b.fineTune?"点击多选 · 方向键移动 10 px":"拖角等比 · 点击多选"]
    if(b.dragging) return ["drag","松开",b.fineTune?"确认局部修改 · Esc 取消":"结束拖动 · Esc 取消"]
    if(a.showHint) return ["result","",a.showHint]
    if(over) return over
    if(t==="select" && b.fineTune) {
        if(a.pathNodeOperation==="path.join") return ["H293","连接","端点已对齐 · 单击连接后共用节点"]
        if(a.pathNodeOperation==="path.open") return ["H294","断开","单击断开 · 在此节点打开闭合路径"]
    }
    if(h.settled && t==="select") {
        const actions={
            locked:["H262","已锁定","在图层中解锁后再编辑"],
            rod:["H263","控制杆","拖动端头调整形状和方向"],
            endpoint:["H064","拖动端点","Shift 锁定原方向，仅改变长度"],
            stretch:["H058","拖动拉伸","Ctrl 绕中心 · Shift 等比"],
            node:["H264","节点","拖动调整相邻边 · Tab 返回粗调"],
            edge:["H265","单击边线","只修改这条边的描边"],
            tangent:["H266","拖动控制柄","调整曲线切线方向与弯曲程度"],
            move:["H267","拖动移动","Shift 单击增减选区 · 右键查看更多"]
        }
        if(actions[b.pointerAction]) return actions[b.pointerAction]
    }
    if(h.newcomer) return ["H001","长按 R","打开操作环 · 拖动空白处框选"]
    return null
}
