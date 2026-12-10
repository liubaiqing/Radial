# 03 · CLI 协议手册

## 连接

运行中的 Trace 提供当前 Windows 用户可连接的命名管道 `\\.\pipe\Trace.Editor`。多实例和测试可用 `SCISKETCH_PIPE` 同时指定服务端与客户端管道名。每行一条 UTF-8 JSON，返回一行 JSON。单条报文应小于 16 MiB。

```powershell
.\release\trace.cmd help
.\release\trace.cmd info
.\release\trace.cmd --file drawing.json
'{"op":"list"}' | .\release\trace.cmd
```

发布包的 `trace.cmd` 调用同目录 `node.exe` 和 `trace.cjs`，开发时也可用 `node trace.cjs help`。客户端等待 30 秒，成功退出码为 0，失败为 1。命令结果含 `ok`；失败通常带 `error` 字符串，批处理子命令失败另带从 0 开始的 `index`。程序行为用 `ok` 判断，错误文案不作为机器接口。

## 命令

绘图、查询、编辑、撤销与导出作用于当前画板。文件保存和打开作用于整个工程。脚本建议传入绝对路径，目录分隔符使用 `/` 或在 JSON 中写成 `\\`。

| 操作 | 参数与结果 |
|---|---|
| `help` | 协议版本为 2，返回公开操作摘要、常见字段、元件分类与常用元件。源代码中的部分补充操作见下表 |
| `info`、`list`、`get` | `info` 返回 `count`、`boardCount`、`activeBoard`；`list` 返回图元列表与画板索引；`get {id}` 返回单个 `item` |
| `add`、`update` | `add {type,x,y,…}` 可自定唯一 `id`，返回 `id` 与新 `item` 并选中；`update {id,…}` 修改已有对象 |
| `select`、`remove` | 传 `id` 或 `ids`；`select {clear:true}` 清空选区 |
| `layer` | `mode: front / back / up / down`，可传 `ids` |
| `align` | `axis: left / center / right / top / middle / bottom` |
| `copy`、`flip`、`nudge` | `copy {dx,dy}` 缺省各 16，`flip` 水平翻转选区，`nudge {dx,dy}` 平移选区 |
| `clipCopy`、`clipCut`、`clipPaste` | Trace 进程内剪贴板；粘贴可传 `dx,dy` |
| `group`、`ungroup` | 按当前选区编组或解组，成功返回 `ids`；图层拖放、锁定等由界面专用方法处理 |
| `cut` | `{x1,y1,x2,y2}` 定义切割线，将支持切割的选中图形分开 |
| `undo`、`redo` | 操作当前画板历史 |
| `artboard` | `action: list / add / switch`；`switch` 传从 0 开始的 `index`；返回 `boardCount` 与 `activeBoard` |
| `new`、`open`、`save` | 新建空工程；打开或保存时传 `path`。直接调用 CLI 时，由调用方决定何时保存当前修改 |
| `export` | 传 `path`、`scope`、`rect`、`dpi`、`transparent`，见下节 |
| `batch` | `{commands:[…]}`。接收 add、update、select、remove、group、ungroup、copy、flip、layer、align、cut、nudge。失败时整批回滚，成功合并成一步历史 |

### 绘制参数

- 常用 `type` 为 `path`、`curve`、`rect`、`ellipse`、`arrow`、`text`、`formula`；元件可传母版名，或 `type:"symbol"` 配合 `symbol`。用 `help` 查询母版。
- 位置用 `x,y`，矩形椭圆用 `w,h`；路径用 `points:[[x,y],…]`，兼容的单段二次曲线用 `quad:[x,y]`。点是图元局部坐标。
- 描边用 `stroke` 与 `width`（逻辑 px），填充用 `fill`（支持 `none`）。文字和公式用 `text`、`size`、`font`、`italic`、`spacing`；`mode` 可切换 `text` 和 `formula`。部分母版支持 `height`、`cap`、`opening`、`expression`、`xmin`、`xmax`。
- `list` 与 `get` 返回完整的图元序列化视图。工程里的局部节点和边字段与命令写入字段各有契约，扩展时查看 `Backend::applyAdd`、`Backend::applyUpdate` 及 [Item 字段](02-架构与数据模型.md#item-字段)。

## 导出

| 范围 | 行为 |
|---|---|
| `content`、`all` | 当前画板可见内容的包围盒，四边各加 8 个逻辑 px；`all` 是默认兼容值 |
| `selection` | 用选区包围盒，绘制其中已选且可见的图元 |
| `crop` | 传场景坐标范围 `rect:[x,y,w,h]`，绘制范围内可见内容 |

扩展名支持 `.svg`、`.pdf`、`.png`、`.jpg`、`.jpeg`。DPI 参数接受 1–9600，默认 96，仅决定位图采样倍率。位图单边最多 32,767 像素、总面积最多 64,000,000 像素；场景范围单边最多 1,000,000 逻辑像素。空范围、无效扩展名与 JPEG 透明请求会失败。对于 PNG、SVG、PDF，`transparent:true` 省去白色背景填充。

## 示例

```json
{"op":"batch","commands":[
  {"op":"add","id":"prism","type":"三棱镜","x":200,"y":140,"size":4.2},
  {"op":"add","id":"caption","type":"text","x":200,"y":430,"text":"色散","size":24},
  {"op":"add","id":"formula","type":"formula","x":560,"y":240,"text":"n=\\frac{c}{v}","size":26}
]}
```

`tests/pipe_client.py` 提供 Python 调用示例，`tests/live_cli.py` 提供运行中的端到端验证。