# Radial Architecture 1.0 · 第一次正式架构升级

ARCH-1.0 · Draft 2 · Trace 0.3.0 基线 fd0f9d8。本文定义目标与验收，实施状态见文末。架构验收先于主题、指针、动态参数、全局提示及品牌迁移。

## 已确认的桌面协作原则

**功能独立、交互共享、界面可替换、用户优先。** 桌面与 CLI 在一个进程内使用同一活动工程、历史和绘制会话。画布负责呈现真实预览并接收用户接管。绘图命令和几何算法应能独立验证，界面自动化、轮盘及正在进行的手势可以使用桌面交互对象。完整软件脱离窗口运行不作为本阶段验收条件。

[InteractionController](../src/interaction/controller.cpp) 统一判断真实输入、CLI 输入、预览归属和批处理冲突。控制器只保存操作归属和输入序号，路径与控制柄仍由画板会话保存。用户接手后，切换画板不会把该路径的控制权交还给 CLI。检查时须覆盖用户接管、跨板恢复、只读查询和解除占用。

## 当前程序架构图

2026-12-19 · 核对基准 af06331 加图形接缝与排列轮廓更新。形状运算预览和正式提交共用几何算法。旧工程按已保存位置恢复，覆盖来源文件前检查迁移确认。

2026-12-17 · PTR-03（基于 95554c3）。src/tools/precision.h 负责读数、锁定字段和几何换算。BoardItem 持有临时输入，向 Main.qml 提供 measurements，鼠标释放与键盘确认共用 finishGesture。等待确认仍占用画布，预览不单独写入工程或历史。

2026-12-17 · 核对基准为 66f2cfa 加本次维护。PageTag 请求新增或切换画板，Backend 通过 documentReplaced 与 boardsChanged 通知 BoardItem 暂停和恢复对应的绘制会话。只有明确结束绘制才提交路径。WorkspaceSettings 统一订阅 SettingsSchema.defaults 中的偏好变更，最近工程列表由工程操作维护，独立于偏好版本通知。网格显示与网格吸附共用间距，分别控制；显示网格仅在 BoardItem 的画布背景绘制。窗口和画布共享主题指针强调色。

2026-12-17 · BRAND-01（基于 80f51b7）。BrandResources 提供 Radial 标题与工程过滤器。DocPill 使用跟随主题的 BrandMark，Windows 资源与 Qt 窗口共用 radial.ico。radial.cmd 和 trace.cmd 均调用 trace.cjs，继续使用 Trace.Editor。Qt 内部 Trace 应用标识和旧草稿路径保持不变。

图中实线表示调用或数据访问，虚线表示状态通知。下节描述目标约束。本图只列已接入的模块。

```mermaid
flowchart TB
    ui --> hint["ContextHint · 右下角单条提示"]
    hint --> rules["HintRules · 情境优先级"]
    board -.->|指针动作和参数读数| hint
    control -.->|接管信号经桌面入口| ui
    brand["BrandResources"] --> ui
    ui --> mark["DocPill / BrandMark"]
    palette -.-> mark
    user["桌面用户"] --> ui["Main.qml · 面板、菜单、三环"]
    ai["AI / radial.cmd 或 trace.cmd"] -->|本地命名管道| cli["CliServer · 占用与版本检查"]
    subgraph desktop["Qt Quick 工作区"]
        ui --> wc["WorkspaceController.qml"]
        wc --> prefs["WorkspaceSettings · 偏好与快捷键"]
        prefs --> schema["SettingsSchema · 默认值、范围、枚举"]
        wc --> schema
        ui --> appearance["AppearancePanel · 外观"] --> prefs
        schema --> catalog["ThemeCatalog · 九套配色与系统明暗"]
        wc --> catalog
        ui --> palette["Theme · 语义颜色"]
        palette --> catalog
        prefs -.->|用户偏好| palette
        palette -.->|辅助色| board
        wc --> ring["轮盘宿主与视图"]
        ui --> board["BoardItem · 指针、工具、辅助绘制"]
        prefs -.->|尺寸、方向、反馈、网格显示与间距| board
        board --> cursor["boardcursor · 命中、操作状态与方向"]
        cursor --> native["ToolCursor · 逻辑落点与高 DPI 栅格化"]
        palette -.->|指针强调色| ui
        ui -.->|大小、对比度与强调色| fallback["WindowPointer · 编辑器普通箭头"]
        fallback --> native
        board --> snapping["snapping · 目标识别与辅助标记"]
        wc --> board
    end
    cli -->|模拟输入| ui
    ui -.->|真实输入| control["InteractionController · 接管与占用"]
    cli -->|访问检查与操作来源| control
    control -->|读取编辑状态| wc
    cli -->|工作区命令| wc
    cli -->|分类| registry["命令注册表 · 领域、条件、影响与批量资格"]
    cli -->|分段调度| batch["EditBatch · 隔离的 Backend 副本"]
    subgraph shared["同一桌面进程内的正式工程"]
        backend["Backend · 应用入口、版本、编辑预览"]
        project["ProjectState · 画板、路径会话、文件与快照"]
        cmd["Backend 领域命令 · src/commands"]
        doc["Document · 图形、图层、选区、历史"]
        backend -->|分派| cmd
        cmd --> doc
        cmd -->|保存| migration["Backend.needsMigration · 旧文件覆盖检查"]
        migration -->|核对来源路径| project
        cmd --> lib["libraryCommand · 本机元件"]
        lib --> storageLib["library.json · 原子替换"]
        board -->|临时样本| lib
        lib -->|独立副本| doc
        cmd --> paths["pathjoin / pathedit · 连接、断开、节点与边"]
        paths --> doc
        cmd --> areas["booleanSelection · 闭合区域计算"]
        areas -->|正式命令| doc
        cmd --> array["arraySelection · 复制与变换"]
        array --> doc
        cmd -->|注入轮廓检测| overlap["arrayOverlaps · 重复排列重叠提示"]
        array -->|调用检测回调| overlap
        overlap --> recorder["InkDevice / InkEngine · 记录可见轮廓"]
        recorder -->|复用作品路径| renderer
        board --> overlap
        array --> transforms["arrayTransforms · 生成变换矩阵"]
        board -->|重复排列预览| transforms
        backend -->|查询连接候选| paths
        doc -->|选区位置尺寸、比例与基准| frame["Document.applySelectionFrame / alignmentAnchor"]
        doc -->|保留图层目标，阻止锁定混选部分写入| layerScope["Document.selectLayers"]
        doc -->|局部路径与外观| shapeInfo["Backend.selectionInfo · 面板只读摘要"]
        doc --> edgePolicy["Item.setOutlineField · 按字段统一描边"]
        cmd -->|单对象更新| edgePolicy
        backend -->|选区描边与预览| edgePolicy
        backend -->|持有| project
        project -->|活动与非活动画板| doc
    end
    backend -.->|画板与路径变更| control
    backend -->|查找领域| registry
    batch -->|校验资格| registry
    board --> precision["Precision · 临时参数与坐标换算"]
    board -.->|实时读数| ui
    board --> tools["PathSession、CutGesture 与 DrawingTools"]
    board -->|含边或无边| cut["Document.cutPreview · 切片与局部补边"]
    cut -.->|预览数据| renderer
    ui -->|editor| backend
    ui --> dialog["ArrayDialog · 重复排列参数"]
    ui --> targets["ObjectMenu / StylePanel · 按目标显示命令"]
    targets -->|经 Main 请求形状预览| board
    board -->|previewBoolean| candidate["Document 临时副本"]
    board -->|传入临时副本| areas
    candidate -->|预览绘制| renderer
    shapeInfo -->|逐字段混合值与命令可用性| targets
    shapeInfo -->|选区能力| objectRing["对象环"]
    targets -->|形状预览期间占用交互| gatePreview["Main.editingActive · 外部写入保护"]
    targets -->|确认操作| backend
    dialog -->|确认| backend
    dialog -->|临时预览| board
    exportInk["导出边界计算"] -->|mixedStrokeBounds| renderer
    cli -->|普通编辑请求| backend
    batch -->|复核后一次提交| backend
    board -->|只读访问及可切割目标判定| doc
    board -->|选区与拖动请求| backend
    backend --> drag["SelectionDrag · 平移和变换"]
    drag -->|应用几何| doc
    backend -.->|changed 等信号| board
    prefs -.->|偏好变化更新版本| backend
    backend -.->|属性通知与换板事件| ui
    ui -->|暂停与恢复绘制| board
    backend --> files["工程文件与自动草稿"]
    backend --> exportSvc["writeArtwork · 只读导出服务"]
    board -->|屏幕作品| renderer["ArtworkRenderer · 作品绘制"]
    renderer -->|按需调整普通虚线| spans["dashSpans · 临时着墨片段"]
    spans --> contours["paintContours · 分部件与接缝"]
    renderer -->|原生节距与实线| contours
    exportSvc -->|导出作品| renderer
    classDef core fill:#EEE9FF,stroke:#7656C9,color:#292043
    classDef boundary fill:#FFF3DB,stroke:#AD7019,color:#533400
    class backend,cmd,project,doc core
    class wc,board boundary
```

**紫色区域**标出共享工程的管理者及其内部实现。入口 [main.cpp](../src/main.cpp) 将同一个 Backend 以 `editor` 注入 QML，并传给 CliServer。领域命令仍是 Backend 的成员函数。批量请求仅在 [EditBatch](../src/interaction/batch.h) 的临时副本上逐条执行，失败不替换正式文档。

**琥珀色节点**标出仍与界面绑定的职责。[CliServer](../src/cli/server.cpp) 通过启动时注入的对象直接调用 [WorkspaceController](../qml/WorkspaceController.qml)，后者可独立运行视图、偏好、快捷键和普通工具选择，轮盘和绘制会话操作需要对应适配对象。[BoardItem](../src/qmlapi/boarditem.cpp) 只读访问活动文档，通过 Backend 请求修改，并叠加选框、控制柄和参考线。导出复用 [ArtworkRenderer](../src/rendering/artwork.cpp) 的作品绘制路径，不经过画布辅助绘制。

### 架构图维护

当入口、跨模块调用、数据所有权、事务边界或渲染路径发生变化时，在同一提交中更新本图及相关说明，记录核对日期和对应代码基准。对照入口代码追踪桌面编辑、CLI 普通命令与批处理、保存和导出，核对每条变化的连线。同步检查 [架构与数据模型](02-架构与数据模型.md) 和文末剩余条件。只在本节维护现状图，其他文档使用链接引用。

## 模块依赖与所有权

QML / CLI → 操作访问控制 → 分领域命令与工具 → 编辑事务 → 工程、文档和几何。底层通过信号和只读状态传递结果，不查找控件。命令执行一次操作，工具持有持续交互，界面负责布局、动画、命中和焦点。高频预览直接使用 C++。每项能力须能独立于界面布局测试。

- ARCH-01 命令注册表负责标识、校验、影响范围、批量资格和分派，按工程、图层、剪贴板、变换、工具与视图划分实现。UI 与 CLI 共用默认值。selection.duplicate 对应 copy，默认偏移 (16,16)，clipboard.copy 对应 clipCopy。
- ARCH-02/03 工程管理者持有路径、画板和活动引用。Document 独占图形、图层、选区和历史。边、节点及工具分别只有一个活动目标。工作区管理视图、模式、吸附、轮盘与面板，引用正式数据。快捷键与配置共享校验来源。
- ARCH-04 工具生命周期为激活、绘制、调整、等待、暂停、提交或取消。Enter 和右键完成后返回选择，Esc 取消，主动换工具提交已能成图的路径。失焦、失去抓取只取消未释放的拖动。每板按稳定 ID 暂存一条路径，恢复工具、锚点和控制柄，不计悬停点。保存、另存、新建、打开、关闭前汇总全部画板，提供返回、明确放弃、全部完成。任一无效则不部分提交。删板须说明路径丢失。不承诺跨进程恢复未完成路径。
- ARCH-05 连续编辑依次开始、预览、提交或取消。有效变化记一次历史，预览和取消不进入历史、版本、自动草稿、正式导出。裁切范围仅属于工作区。
- ARCH-06/07 同一桌面工程服务人和 AI。来源由入口确定。安全查询标记预览且不结束编辑。用户输入、拖动、调色、待续锚点、模态、裁切优先于外部修改，含模拟输入。用户可接管 AI 预览，悬停不接管。拒绝返回 USER_BUSY，不排队。其他板暂停路径不妨碍当前板普通编辑。状态包含运行会话、工程、画板身份和单调版本。请求可选 expectedRevision、expectedProjectId、expectedBoardId，冲突返回 STATE_CONFLICT。换板、选区、模式、工具、设置、正式修改和撤销均使旧状态失效。
- ARCH-08 批量子命令只修改隔离状态。失败返回索引，保留历史分支和选区。成功一次发布与撤销。外部批次按约 4 ms 预算分段，提交前重查状态和连接。按实际生成方式刷新，不添加演示动画或抢视角。
- ARCH-09/10 背景、作品和编辑反馈分离。导出只使用作品。主题语义颜色同时服务 QML 和辅助渲染，不修改作品颜色。保留 Qt 绘图技术与现有视觉。
- ARCH-11/12 设置统一定义类型、范围、默认值及存储。品牌集中管理。保留 .trace、旧 CLI、Trace.Editor、草稿和偏好。后续鸢尾和暮紫为浅深默认，另有极夜、松石、琥珀、蔷薇、白纸、墨黑、深海，正式图标为 05 三重环。

## ARCH-13 · 实施和验收

R0 基线 → R1 命令 → R2 工作区、设置及身份 → R3 编辑隔离与访问控制 → R4 工具与会话 → R5 渲染及主题基础 → R6 调度 → R7 品牌与测试拆分 → R8 回归。每阶段单独提交，保留可回退版本。

|场景|要求|
|---|---|
|T01–04|线宽预览中查询不提交，输入时拒绝模拟 Delete，锚点之间拒绝修改，用户接管保留预览|
|T05–06|换板后旧请求冲突，撤销后版本递增|
|T07–09|末条失败无通知，保留 redo，拖动超过 600 ms 取消后草稿无预览|
|T10–12|切板恢复路径，关闭提示多板，批处理中用户优先|
|T13–15|去掉界面入口仍能执行，非法请求无副作用，主题不改变作品和导出|

运行 tests/ui_test.py 和 tests/live_cli.py，验证旧工程、四种导出、设置及真实输入。tests/architecture_perf.py 使用 100、1000、10000 个图形记录同步至交换帧耗时、输入往返、批量创建和修改、曲线、拖动、撤销、峰值工作集。比较相同条件下中位数及 P95，稳定退化超过 10% 需归因。记录测量边界，不以单次波动代替结论。

## 实施记录与验收边界

|阶段|可回退提交|落地范围|
|---|---|---|
|R0|65f3899|建立性能脚本和可选的帧时间记录|
|R1|952afa8|拆分工程、图层、选区、几何和剪贴板命令，共用副本和选区更新|
|R2|deb117b|工作区控制器、设置约束、会话身份、工程及画板身份、版本条件|
|R3|9daddf1|CLI 访问检查、预览前的文档快照、隔离批量编辑和分段调度|
|R4|2599c49|每画板暂存路径、恢复控制柄、保存或关闭前处理未完成路径|
|R5|5060c7b|屏幕和导出复用 ArtworkRenderer，辅助色与作品分离|
|R6|87bc7fe|提交前重新检查用户输入和版本，双连接并发验证|
|R7|ea291ad|品牌常量、绘制构造函数、独立测试源码|
|R8|2d14c9b|候选构建、桌面和管道回归、性能对照、文档同步|
|后续|1ffa645、a00062d|只读文档、独立导出、交互接管与性能优化|
|R9|d81f775|注册表、工程状态、工具、设置和主题边界、独立审查与复测|
|九套主题|78cadbb|外观卡片、系统明暗联动、白色画布及导出一致性回归|
|PTR-01/02|e2f45dc|工具指针、共享命中、方向、角标、吸附与设置|

### R9 架构完整性收尾

- Backend 对外仅提供只读 Document。画布选择与变换走显式接口，[SelectionDrag](../src/tools/selectiondrag.cpp) 独立计算几何，[writeArtwork](../src/services/export.cpp) 在预览时使用已提交快照。
- CLI 不再逐请求查找窗口属性。独立 QQmlEngine 测试无需创建 Main、BoardItem 或窗口。桌面仍负责启动接线，模拟输入和截图需要实际窗口。轮盘与路径结束依赖相应交互对象。当前没有单独的无窗口 CLI 进程。
- [注册表](../src/commands/registry.cpp) 定义领域、参数说明、默认影响、前置条件及批量资格。桌面、CLI、批处理和 help 共用定义。动态参数规则在领域处理器执行，混合读写请求由 readOnly 判断。Backend 继续作为 QML 入口和事务协调者，领域实现仍可使用其成员函数。
- [ProjectState](../src/workspace/projectstate.cpp) 负责画板换入换出、删除、工程替换与快照。控制器持有一份工程状态。路径推进和三次曲线控制柄由 PathSession 计算，切割阈值与间距由 CutGesture 决定，BoardItem 负责实际输入和预览呈现。
- SettingsSchema 同时提供持久化默认值、CLI 校验、设置面板范围和导出选项。裁切、切割手柄和工具提示颜色由 Theme 管理。调色盘色谱、示例图形和作品默认描边属于绘图数据，独立于界面配色。
- 独立代码审查发现空选区微移、对齐与翻转的兼容性问题，已恢复旧批处理行为并加入测试。transform 接受六元素矩阵，角度使用 rotate。
- 抓取期间忽略额外的 hoverMove，更改测试以按下后的图像为基准，分别验证预览、悬停干扰、松手与最终控制向量。此处消除了可构造的干扰，早期组合断言缺乏现场数据，无法唯一归因。

### R9 候选版验证

2026-12-15，Windows，Qt 6.8.3 MinGW，100% 缩放。代码基线 a00062d，发行目录基线文件 Trace.exe，候选文件 Trace-R9Test.exe。测试时未覆盖基线。完整 SHA256、每轮时间与样本见[交替测量](validation/r9-paired.jsonl)及[间隔测量](validation/r9-settled.jsonl)，复测方法见[构建与验收](04-构建与验收.md)。

- 运行 `cmake --build build/ninja -j 8`、`python -X utf8 tests/ui_test.py` 和 `python -X utf8 tests/live_cli.py`。候选版桌面 387 项通过，管道联调通过，覆盖命令元数据、设置非法字段整组拒绝、用户接管、批量回滚、图层、旧工程与 8 个示例、SVG/PDF/PNG/JPG。旧版截图检查沿用历史用途。
- 表格数值为各版本全部请求合并的中位数/P95，单位毫秒，P95 用最近秩。峰值为工作集最大值。前三档每版各四轮，每项 20 次，单击 80 次。千图形额外关闭帧日志各六轮，每项 30 次，单击 120 次。帧时间从同步开始到交换完成。批量含每轮冷启动请求。
- 曲线提交只追加单个未分组对象时，历史复用上一份已提交的 JSON 前缀。对象数量或顺序不符合条件时回退到完整序列化。另有撤销、重做与完整快照等价测试。

|对象数|版本|批量|撤销|拖动|单击输入|曲线完成|帧|峰值 MiB|
|---|---|---|---|---|---|---|---|---|
|100|基线|3.608/385.035|9.100/21.426|2.152/12.189|2.808/9.610|4.097/8.577|8.276/15.135|252.1|
|100|R9|4.714/394.795|11.671/22.565|1.357/3.104|3.374/14.171|4.494/7.933|8.374/14.493|251.5|
|1000|基线|27.527/385.670|16.806/19.022|2.315/4.551|2.519/9.190|8.264/15.243|13.350/17.919|258.8|
|1000|R9|14.555/394.899|18.409/20.585|2.759/14.093|2.439/14.869|4.733/7.478|13.457/17.549|254.0|
|10000|基线|97.698/499.617|69.566/72.676|8.884/40.755|23.802/29.310|69.425/73.494|31.647/43.600|322.9|
|10000|R9|96.370/474.548|68.557/73.750|8.931/27.958|23.825/27.639|18.314/20.212|31.156/43.179|287.9|
|1000|基线|25.578/407.011|17.307/21.234|2.255/5.763|2.502/13.515|9.379/12.714|关闭|259.9|
|1000|R9|23.604/396.376|17.842/21.523|2.489/14.141|2.361/13.235|2.743/10.982|关闭|254.7|

**千图形延迟复核**。连续请求的曲线完成 P95 下降，但无帧日志的拖动 P95 从 5.763 上升到 14.141 ms，基线和候选分别有 1 和 2 个请求超过 10 ms。为区分排队影响与独立操作，以下额外四轮每版各 80 次拖动和曲线完成，在这两种请求前各等待 80 ms，等待时间不计入统计。该对照只说明不同输入节奏的影响，不能直接归因到特定线程。

|对象数|版本|批量|撤销|拖动|单击输入|曲线完成|帧|峰值 MiB|
|---|---|---|---|---|---|---|---|---|
|1000|基线|22.690/32.898|17.277/19.289|4.431/7.811|2.413/5.072|10.191/14.363|关闭|283.0|
|1000|R9|9.767/38.218|17.972/20.876|4.409/7.076|2.388/4.679|3.506/6.196|关闭|267.1|

[相同样本量的连续请求](validation/r9-extended.jsonl)取消两处 80 ms 等待，仍每版四轮、每轮 20 组。

|对象数|版本|批量|撤销|拖动|单击输入|曲线完成|帧|峰值 MiB|
|---|---|---|---|---|---|---|---|---|
|1000|基线|23.034/30.157|17.339/19.876|2.070/4.166|2.480/14.485|8.141/11.583|关闭|271.9|
|1000|R9|8.343/31.245|17.636/21.177|2.054/5.031|2.497/14.678|2.588/5.124|关闭|257.1|

**验收判断**。千图形曲线完成在连续和间隔两种测量中均有改善，万图形的曲线完成与峰值工作集也下降。连续拖动中位数接近，P95 增加 0.865 ms。逐轮 P95 两轮较快、两轮较慢，间隔对照未出现同方向变化。保留该风险，不能据此判断所有输入节奏下都更快。百图形批量、撤销和单击在短测中也有波动。帧测量包含同步与显示等待，不能用作纯几何计算耗时。当前结果仅适用于本机合成工程，未验证独立安装环境和所有显示设备。

### R9 前的千图形拖动专项复测

[十轮交替记录](validation/drag-after.jsonl) 使用下文同一脚本加 `--medium --no-frames`，每轮交换先后顺序，每版 50 个拖动请求。Trace 为 R8 发行程序，Trace-ArchTest 为本次构建 1C9FBC43DE3B6D7DC42CE35F580E4661BBFD52C5C89C285B690214EAAA89C432。拖动中位数/P95 从 4.847/17.379 降至 3.877/15.418 ms。曲线完成中位数/P95 从 9.502/15.406 变为 9.331/17.983 ms，尾延迟仍有波动。前两轮优化分别只做边界缓存、再加历史复用，拖动 P95 分别为 26.692 和 19.805 ms。最后增加命中粗筛并跳过移动及外框缩放无用的吸附锚点构建。

### R8 历史性能记录

2026-12-15，Windows 同机 Qt 6.8.3 MinGW，缩放 100%。同一 release 目录，按旧版 Trace、候选 Trace-ArchTest 顺序交替三次。设置 TRACE_TEST_EXE 为对应文件，运行 `python -X utf8 tests/architecture_perf.py build/side-程序名.jsonl`。[原始记录](validation/architecture-1.0.jsonl) 的 revision 是测试脚本所在版本，app 区分二进制。旧版 SHA256 为 8CF5A71316F03ACE19E4B6E05DD7BCF5A73B72D096392A209EF5F09C2AF9ABE5，候选为 832D69F0855AC1028A0D02426417E68BCF383C5C028F524CFDC1D56C58D1E82E。

各列为合并样本的中位数/P95，单位毫秒，内存取三轮工作集峰值最大值。每档每版本各 15 次批量、撤销、拖动、曲线完成，60 次单击。批量为新增 12 个矩形并修改 1 个。输入和拖动计管道往返，帧计同步开始至交换完成，旧版无该计时，不能直接比较帧耗时。

|对象数|版本|批量|撤销|拖动|输入|曲线|帧|峰值 MiB|
|---|---|---|---|---|---|---|---|---|
|100|基线|27.73/418.72|7.83/11.76|3.13/11.20|3.62/8.44|5.56/10.26|无|250.7|
|100|候选|15.97/384.58|8.47/13.22|2.24/10.98|3.70/9.24|5.50/14.79|0.43/13.16|251.0|
|1000|基线|110.78/470.79|16.36/25.51|4.64/40.69|3.07/15.21|8.92/13.47|无|257.6|
|1000|候选|22.74/399.18|15.80/22.34|15.93/26.92|3.33/17.18|9.86/22.30|12.79/17.83|257.8|
|10000|基线|968.22/1365.21|70.72/83.95|27.92/99.47|24.64/46.42|68.92/85.20|无|421.5|
|10000|候选|97.75/480.80|68.51/72.74|27.35/101.40|23.70/45.56|68.68/70.84|31.84/40.20|329.9|

千图形首轮拖动中位数差距较大。反转顺序，使用同一脚本追加 `--medium --no-frames`，各跑五轮，[复测数据](validation/medium.jsonl) 中旧版与候选拖动分别为 8.285/16.564 和 6.778/22.240 ms，曲线完成分别为 8.736/12.584 和 9.264/14.014 ms。中位数差距未稳定重现，但拖动与曲线的尾延迟仍需排查。复测后段与增量构建时间接近，未隔离系统负载。尚不能判定性能全面达标。下一步用相同帧采样构建、固定负载和更长序列分别测量事件等待与绘制时间。

### R8 历史发行目录回归

候选桌面 376 项通过。清除测试脚本末尾多余空行后重新构建，最终 Trace.exe SHA256 为 E4FBE3E67F370C8A093C9621BF6AFE543A7B836B7E6992D291C95B5A02406FA3。设置 TRACE_TEST_EXE=release/Trace.exe，运行 python -X utf8 tests/ui_test.py 和 python -X utf8 tests/live_cli.py。桌面首轮曲线逐点控制与终点预览组合断言失败，随后原样连续两轮均 376/376。原因未定位，保留间歇失败记录。CLI 通过，含撤销与重做、双连接冲突、跨板恢复、四种格式、8 份示例和草稿。尚未对所有旧版本用户偏好或独立安装环境进行兼容性验证。
