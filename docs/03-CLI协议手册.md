# 03 · CLI 协议手册

调用 `{"op":"help"}` 可读取 `commands`。每个协议操作提供 parameters、effect、batch、condition、resource。parameters 为人读参数说明，condition 描述基础可用条件，action 类操作须结合具体参数判断副作用。resource 是供表现层映射的稳定键。旧别名在查表前规范化。selection.update 将 fields 原子应用到选区，本身不接受嵌套批处理。空选区的 nudge、align、flip 保持原来的空操作语义。


## 工作区安全与兼容

推荐使用 `radial.cmd`，原 `trace.cmd` 仍可使用。两个入口共享同一客户端和管道。新工程建议显式指定 `.radial`，已有 `.trace` 可继续读写。

桌面和自动化共用活动工程。客户端先读 info，保存 sessionId、projectId、boardId 和 revision，再把对应 expectedSessionId、expectedProjectId、expectedBoardId、expectedRevision 作为写请求的顶层字段。字段均可选。版本只比较是否一致，不能由撤销步数推算。示例中的身份须替换为上一步实际值。

```json
{"op":"selection.duplicate","expectedBoardId":"<boardId>","expectedRevision":128}
```

响应字段 `interactionOwner` 表示当前交互归属，`none` 为空闲，`cli` 为外部操作，`user` 为用户占用。它不代表单个客户端身份。切回用户接手的路径后仍需等待用户完成或取消。USER_BUSY 表示当前操作受到保护，STATE_CONFLICT 表示工作区已变化。停止写入，重新读取状态和目标再决定下一步。请求不会在服务端自动重放。busy 表示交互占用，previewActive 表示存在活动交互，读取到的显示值可能为预览。存在暂停的未完成路径时，保存、替换工程或删除对应画板也可能被拒绝。遇到客户端超时先查询结果，避免重复创建。

selection.duplicate 与 copy 均创建副本，clipboard.copy 与 clipCopy 写入进程内剪贴板。project.new、project.open、project.save、board.create、board.activate、board.delete、tool.curve.cubic、view.fitWindow、view.resetCenter 等接受原命令参数。可用别名见 src/commands/registry.h。settings 的 get 禁止携带 fields。工作区交互仍需运行中的桌面实例。

## 连接

运行中的 Radial 提供当前 Windows 用户可连接的命名管道 `\\.\pipe\Trace.Editor`。多实例和测试可用 `SCISKETCH_PIPE` 同时指定服务端与客户端管道名。每行一条 UTF-8 JSON，返回一行 JSON。单条报文应小于 16 MiB。

```powershell
.\release\radial.cmd help
.\release\radial.cmd info
.\release\radial.cmd --file drawing.json
'{"op":"list"}' | .\release\radial.cmd
```

发布包的 `radial.cmd` 调用同目录 `node.exe` 和 `trace.cjs`，开发时也可用 `node trace.cjs help`。客户端等待 30 秒，成功退出码为 0，失败为 1。命令结果含 `ok`；失败通常带 `error` 字符串，批处理子命令失败另带从 0 开始的 `index`。程序行为用 `ok` 判断，错误文案不作为机器接口。

## 命令

绘图、查询、编辑、撤销与导出作用于当前画板。文件保存和打开作用于整个工程。脚本建议传入绝对路径，目录分隔符使用 `/` 或在 JSON 中写成 `\\`。

| 操作 | 参数与结果 |
|---|---|
| `help` | 协议 2，返回 version、operations、usage、curveForms、mathShapes 和教材母版。common 是旧版八个推荐母版，实际元件环查询 ring |
| `info`、`list`、`get` | `info` 返回 `count`、`boardCount`、`activeBoard`；`list` 返回图元列表与画板索引；`get {id}` 返回单个 `item` |
| `add`、`update` | `add {type,x,y,…}` 可自定唯一 `id`，返回 `id` 与新 `item` 并选中；`update {id,…}` 修改已有对象 |
| `select`、`remove` | 传 `id` 或 `ids`；`select {clear:true}` 清空选区 |
| `layer` | `mode: front / back / up / down`，可传 `ids` |
| `align` | `axis: left / center / right / top / middle / bottom / spaceX / spaceY`。后两项要求至少三个未编组对象，按外框左边或上边排序，固定首尾并均分剩余空间。空间不足时可出现负间距 |
| `copy`、`flip`、`nudge` | `copy {dx,dy}` 缺省各 16，`flip` 默认左右翻转，`axis:vertical` 上下翻转，`nudge {dx,dy}` 平移选区 |
| `clipCopy`、`clipCut`、`clipPaste` | Radial 进程内剪贴板；粘贴可传 `dx,dy` |
| `group`、`ungroup` | 按当前选区编组或解组，成功返回 `ids`。层级操作见 layers |
| `cut` | `{x1,y1,x2,y2,gap?,bordered?}` bordered 为布尔值，true 含边，默认 false 无边。直接命令仍需先选中目标。通过工具模拟输入时支持单击、框选后继续切割。指定无限直线和两侧的总间距。gap 为 0–1000 画布 px，默认 6，设为 0 可原位切割。返回 ids 和 gap。两个端点须不同，选中对象均未被穿过时返回失败 |
| `undo`、`redo` | 操作当前画板历史 |
| `artboard` | `action: list / add / switch / delete`；删除需要 `confirm:true`。切换和删除传从 0 开始的 `index`；返回 `boardCount` 与 `activeBoard` |
| `new`、`open`、`save` | 新建空工程；打开或保存时传 `path`。直接调用 CLI 时，由调用方决定何时保存当前修改 |
| `export` | 传 `path`、`scope`、`rect`、`dpi`、`transparent`，见下节 |
| `batch` | `{commands:[…]}`。接收 add、update、select、remove、group、ungroup、copy、flip、layer、align、cut、nudge、stroke、part、rotate、transform、layers。成功返回 results，失败时整批回滚，成功合并成一步历史 |

### 绘制参数

- 常用 `type` 为 `path`、`curve`、`rect`、`ellipse`、`arrow`、`text`、`formula`；元件可传母版名，或 `type:"symbol"` 配合 `symbol`。用 `help` 查询母版。
- 位置用 `x,y`，矩形椭圆用 `w,h`；路径用 `points:[[x,y],…]`，兼容的单段二次曲线用 `quad:[x,y]`。点是图元局部坐标。
- 对单个对象使用 `{"op":"update","id":"o1","stroke":"#297B9C"}` 或对选区使用 `{"op":"stroke","fields":{"stroke":"#297B9C"}}`，都会移除对应边的局部颜色覆盖，保留局部线宽、透明度和线型。要同时统一其他属性，请显式传入相应字段。旧脚本若要保留异色边，更新位置、尺寸时应省略 `stroke`。
- 描边用 `stroke` 与 `width`（逻辑 px），填充用 `fill`（支持 `none`）。文字和公式用 `text`、`size`、`font`、`italic`、`spacing`；`mode` 可切换 `text` 和 `formula`。旧工程的母版参数字段不代表 CLI 可执行科学计算。
- `list` 与 `get` 返回完整的图元序列化视图。工程里的局部节点和边字段与命令写入字段各有契约，扩展时查看 `Backend::applyAdd`、`Backend::applyUpdate` 及 [Item 字段](02-架构与数据模型.md#item-字段)。

## AI 调用顺序

1. 使用 `help` 查询当前程序能力，`info` 读取 name、path、dirty、activeBoard、boardCount、count、canUndo 和 canRedo。客户端将 JSON 写到标准输出。程序未运行可执行 `radial.cmd start`，返回 pid 后等到 help 成功再操作。不要重复启动同一管道。
2. 读取 `list` 与 `layers`，为新图形指定稳定的 id。用 batch 组合编辑，用 get 和 selection 校验结果，必要时 undo。所有下标从 0 开始。切换工程前检查 dirty 并先保存应保留的内容。
3. 用 view 适应窗口，snapshot 查看整个编辑界面，export 输出图稿。原生文件选择框请直接使用 open、save、export 的绝对路径参数。当前用户下的客户端共享活动工程、选区、视图、剪贴板和设置，不应并发编辑同一窗口。

### 工程、画板和选择

| 请求 | 效果 |
|---|---|
| `renameProject {name}` | 工程内改名，1–160 个 UTF-16 代码单元。save 时写入文件，不改磁盘路径 |
| `project` | 返回示例名列表和草稿路径。action=example 传 name 打开示例，action=draft 立即写草稿 |
| `project {action:"fileInfo",path}` | 返回 file，包含文件名、目录和是否存在 |
| `project {action:"destination",folder,naming,format}` | 按本地目录、命名规则和格式计算导出文件名。返回 destination，不写入文件。naming 可为 timestamp、compact-time 或 project-board，format 可为 svg、pdf、png、jpg |
| `project {action:"delete",path,confirm:true}` | 仅限当前已保存工程，path 必须与 info 返回值完全一致，成功移入回收站。不会弹出二次确认 |
| `artboard {action:"delete",index,confirm:true}` | 删除指定画板。删除最后一张后保留空白画板 |
| `catalog` | subjects 为元件分类，可传 query 搜索或 name 获取 preview。数学图形使用 help.mathShapes 中的中文名作为 add.type，正多边形 sides 为 3–256 |
| `selection` | 返回选中对象 ids 和首个对象的 selection 属性。proportional 表示图形自身的比例约束。切片可用 update 指定 sceneDimensions:true 及 w 或 h 来单独调整可见尺寸 |
| `rotate {degrees}` | 以选区中心相对旋转。绝对角度使用 update 的 rotation |
| `transform {matrix:[a,b,c,d,dx,dy]}` | 对选区施加可逆场景变换，坐标计算见下文 |

矩阵次序与 QTransform 一致，横坐标为 a·x+c·y+dx，纵坐标为 b·x+d·y+dy。直接变换允许改变比例。需要保留标准形状时使用等比矩阵。

### 图层和局部编辑

- `layers` 返回从前到后的层级行。action=select 或 delete 传 ids，rename 传 id 和 name，move 传 id、target、placement（before、after、into 或 root，移至根层时省略 target）。flag 传 id、flag（hidden、locked、expanded）及布尔 value。明确指定 all:true 可操作全部图层。删除组同时删除其子层，保留成员用 ungroup。
- `stroke` 作用于选区，`part` 传 id 与 edge 或 node 选择局部，省略 fields 可查询。part 返回 nodes 场景坐标和边索引关系。action=clear 退出局部选择。节点 fields 支持 x、y 或 nodeMode（corner、smooth、symmetric）。控制柄用 edge 和 fields 中的 handle（1 或 2）、x、y。
- stroke 与边编辑的 fields 支持 stroke、width、opacity（0–1）、pattern（none、solid、dash、dense、loose、dot、dashdot、dashdotdot、double）、cap（butt、round、square）、start、end、startLength、startWidth、endLength、endWidth。端点值可用 none、stealth、latex、triangle、triangleOpen、hook、bar、diamond、diamondOpen、square、squareOpen、circle、circleOpen。

### 多段曲线

`add` 指定 type=curve，points 是相对于 x、y 的坐标。form=quadratic 或 arc 时按起点、控制点或经过点、终点排列，后续每段追加两个点。圆弧的三点不可共线。form=cubic 或 spline 至少两个锚点，cubic 可传与锚点等长的 handles 向量数组，省略时自动生成切线。

```json
{"op":"batch","commands":[
  {"op":"add","id":"ray","type":"curve","form":"cubic","points":[[0,0],[60,25],[110,0]],"handles":[[20,0],[10,20],[15,5]]},
  {"op":"stroke","fields":{"stroke":"#6441D6","width":2,"end":"triangle"}},
  {"op":"part","id":"ray","edge":0,"fields":{"pattern":"dash"}}
]}
```

### 窗口与偏好

| 命令 | 可用操作 |
|---|---|
| view | action=get、fit、actual、center 或 set，set 可传 zoom（百分数 1–1600）、panX、panY、fineTune、panel（closed、style、layers） |
| settings | 无参数读取 values、ranges、choices。传 fields 对象修改其中的键，目录 exportFolder 为 file:/// URL 或空字符串，设置在本机持久化 |
| shortcuts | 读取 bindings，用 action=set、id 和 key（如 Ctrl+J）改键，action=reset 恢复所有默认键 |
| tool | 无参数列出 tools。action=set 传 name，place 另传 symbol 和可选 sides。finish 提交完整段，cancel 取消 |
| ring | action=open 传 name（main、library、object）和可选 subject（常用、物理、数学、化学）。wheel 传 delta，pick 用 entries 的 index。操作环选切割后读取 cuts，用 action=cut 和 index 0（含边）或 1（无边）。选中曲线后读取 curves，用 action=curve 和对应 index 选定绘制方式。close 关闭 |
| snapshot | path 指向 PNG，返回图片宽高和 pixelRatio。包含窗口控件，不替代导出 |
| ui | action=inspect 查询有名称的可见控件及中心坐标。click、double、hover 用 x、y，drag 加 x2、y2，可传 button（left、middle、right）和 shift、ctrl、alt。key 传 Qt PortableText 按键组合，text 传 text 写入已聚焦的输入框 |

ui 使用窗口逻辑像素。截图像素除以 pixelRatio 得到窗口坐标。画布点的窗口坐标等于 view.origin 加画布点乘 zoom/100。ui 返回成功表示动作已投递，需要再次查询状态确认业务结果。输入仅面向 Trace 的 Qt 窗口，外部应用、原生文件对话框、系统窗口管理和物理长按时序不在此接口内。

## 导出

| 范围 | 行为 |
|---|---|
| `content`、`all` | 当前画板可见内容的包围盒，四边各加 8 个逻辑 px；`all` 是默认兼容值 |
| `selection` | 用选区包围盒，绘制其中已选且可见的图元 |
| `crop` | 传场景坐标范围 `rect:[x,y,w,h]`，绘制范围内可见内容 |

扩展名支持 `.svg`、`.pdf`、`.png`、`.jpg`、`.jpeg`。DPI 参数接受 1–9600，默认 96，仅决定位图采样倍率。位图单边最多 32,767 像素、总面积最多 64,000,000 像素；场景范围单边最多 1,000,000 逻辑像素。空范围、无效扩展名与 JPEG 透明请求会失败。对于 PNG、SVG、PDF，`transparent:true` 省去白色背景填充。

## 从命令行完成一幅图

以下 PowerShell 示例连接已打开的空白工程，创建一条三次贝塞尔曲线并导出为透明 SVG。每一步都检查退出码，重复执行前请改用新的对象 ID 和输出文件名。

```powershell
$OutputEncoding = [Text.UTF8Encoding]::new($false)
function Invoke-TraceRequest($Request) {
    $reply = $Request | ConvertTo-Json -Depth 12 -Compress | .\release\radial.cmd
    if ($LASTEXITCODE -ne 0) { throw $reply }
    return $reply | ConvertFrom-Json
}
$state = Invoke-TraceRequest @{ op="info" }
if ($state.count -or $state.dirty) { throw "请使用空白工程" }
$file = Join-Path $PWD "curve.svg"
if (Test-Path -LiteralPath $file) { throw "输出文件已存在" }
Invoke-TraceRequest @{ op="add"; type="curve"; form="cubic"; id="curve1"; points=@(@(0,0),@(60,50),@(120,0)) }
Invoke-TraceRequest @{ op="stroke"; fields=@{ width=2; stroke="#6343DC" } }
Invoke-TraceRequest @{ op="view"; action="fit" }
Invoke-TraceRequest @{ op="export"; scope="selection"; transparent=$true; path=$file }
```

## 批处理示例

```json
{"op":"batch","commands":[
  {"op":"add","id":"prism","type":"三棱镜","x":200,"y":140,"size":4.2},
  {"op":"add","id":"caption","type":"text","x":200,"y":430,"text":"色散","size":24},
  {"op":"add","id":"formula","type":"formula","x":560,"y":240,"text":"n=\\frac{c}{v}","size":26}
]}
```

`tests/pipe_client.py` 提供 Python 调用示例，`tests/live_cli.py` 提供运行中的端到端验证。

## 外观设置

```json
{"op":"settings","action":"set","fields":{"theme":"dusk"}}
```

用 `{"op":"settings"}` 查询。返回的 `values.theme` 是持久化偏好，顶层 `effectiveTheme` 是只读的当前配色。默认 `system` 跟随系统明暗。固定值可用 iris、dusk、lagoon、peony、paper、aurora、ember、cobalt、ink。未知值与写入只读字段均会被拒绝。

## 指针偏好

```json
{"op":"settings","action":"set","fields":{"cursorSize":28,"cursorFollow":true,"cursorBadges":true,"snapMarkers":true,"cursorContrast":false}}
```

以上为默认值。cursorSize 仅允许 22、28、36。其余依次表示方向跟随、操作角标、吸附标记和高对比度。snapMarkers 和实际吸附开关 snap 相互独立。

直接激活工具使用 `{"op":"tool","action":"set","name":"cutBordered"}`。原有工具标识 cut 对应无边切割。已选中图形时可直接执行 `{"op":"cut","x1":50,"y1":0,"x2":50,"y2":100,"bordered":true}`。

设置 showGrid（布尔值）控制网格显示，独立于 snapGrid，二者共享 gridStep。

设置 liveParameters（布尔值，默认 true）控制鼠标旁的实时读数。直接创建图形继续使用 add 等结构化命令。

## 位置与外观参数

独立直线和箭头支持通过 `update` 或 `selection.update` 更新 `lineParameters`。起终点字段为 startX、startY、endX、endY（画布坐标）。先计算端点，再按 length（正数，px）与 angle（逆时针，度）修改终点。绑定其他图形的连接线不开放此操作。

图形整体不透明度 `objectOpacity` 的范围为 0 到 1，默认 1。它与填充和描边自身的透明度相乘。普通文字支持 `bold`、`italic` 和字距 `spacing`（px）。省略新字段的旧工程按原始默认值加载。

多选通过 `selection.update` 提交 `fields.frame`，可指定 x、y、w、h 和布尔值 lockRatio。坐标指联合框左上角。对齐可传 `reference:"last"`，以最后选中的图形为基准。锁定混选时 `selection` 返回只读摘要，可编辑 ids 为空。

矩形圆角使用 cornerRadius，填充不透明度 fillOpacity 范围为 0 到 1。文字行距 lineHeight 取 0.5 至 10，textAlign 支持 left、center、right。描边转角 join 支持 miter、round、bevel。

## 路径、形状运算与重复排列

`path.edit` 的 insert 可传 `at:[x,y]` 指定画布上的点击位置，省略时插入中点。`path.open` 在开放路径的内部节点将路径拆成两段，不接受开放端点。


以下命令直接发往桌面实例，遵循用户占用和版本校验。节点和边用从零开始的当前索引，拓扑改变后需重新查询。当前不纳入 batch。

| op | 请求字段 |
|---|---|
| path.join | id、node、otherId、otherNode。不同路径的端点须重合。同一路径的首尾可补直边闭合 |
| path.open | id、node。在闭合路径的指定节点断开 |
| path.edit | id 和 action。insert、line、curve 指定 edge，remove 指定 node，reverse 反向 |
| boolean | 先选中闭合轮廓。mode 为 union、subtract、intersect、xor 或 divide |
| array | 对当前选区使用 mode 为 linear 的 dx、dy 或 radial 的 degrees、cx、cy。count 包含原件，为 1 时只变换原件，默认 2，最大 256，一次新增不超过 10000 个对象 |

成功结果的 ids 为当前选区，顺序不表示层级。

## 旧工程覆盖与本机元件

- 打开含旧几何关系的工程时保留已保存的形状。覆盖来源文件时，若 `save` 返回 `MIGRATION_REQUIRED`，请另存新文件，或在用户确认移除旧关系后发送 `confirmMigration:true`。仅接受布尔真值，字符串不生效。
- `library` 使用 action。list 只读并返回 names。save 保存当前选区，需要 name，重名拒绝。place 传 name、x、y，将副本包围框中心放到画布指定位置，返回 ids。delete 传 name 和布尔值 confirm=true。名称 1 至 80 字，禁止路径分隔符和控制字符。
- 新命令通过共享工程执行，均不在 batch 许可列表中。自定义元件可通过 `ring` 的 library 环和「我的」分类访问。

## 属性与菜单专项补充 · 2026-12-19

selection 返回的 selection 对象含 mixedFields、mixedFillOpacity、canGroup、canUngroup、canBoolean、canDivide、canAlign、canDistribute 和 alignmentReference。selection.update 的 fields.fillColor 只替换填充颜色，保留各自透明度。array 成功返回 overlap 布尔提示。普通 align 保留空选区空操作和单选相对原点的旧行为。自动化脚本可显式传 reference 为 selection 或 last。

## 图形系统更新 · 2026-12-19

stroke 的 fields.pattern 选择普通虚线时写入 fitDashCorners 样式标记。读取旧工程不补写该标记。path.join 合并两条独立路径时，接点存在箭头将返回失败，保留原路径。array 的 overlap 使用作品轮廓，不含辅助标记。
