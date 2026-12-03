# 03 · CLI 协议手册

## 1. 通道

- 命名管道：`\\.\pipe\Trace.Editor`（`SCISKETCH_PIPE` 可改名，用于多实例与测试隔离）。
- 一行一条 JSON 命令，回一行 JSON 结果；成功 `{"ok": true, …}`，失败 `{"ok": false, "error": "…"}`。
- 只允许当前用户连接；单条报文上限 16 MB。

客户端：

```powershell
.\trace.cmd help
.\trace.cmd list
.\trace.cmd --file drawing.json
echo '{"op":"list"}' | .\trace.cmd
```

Python 侧可直接 `from tests.pipe_client import send`；`python tests/live_cli.py` 是完整验收脚本。

## 2. 命令

| 用途 | 命令与参数 |
|---|---|
| 查询 | `help`（protocol=2、操作、字段、分类、常用、画板）、`info`、`list`、`get {id}` |
| 绘制 | `add {type,x,y,…}` 返回 `id`；`update {id,…}`；`remove {id}` |
| 选取 | `select {ids:[…]}` 或 `select {id}` + `extend` |
| 几何 | `points`：`[[x,y],…]`；曲线用 `quad`；矩形椭圆用 `w,h`；元件用 `type: 母版名` |
| 编排 | `layer {mode: front|back|up|down}`、`align {axis: left|center}`、`copy {dx,dy}`、`flip` |
| 切割 | `cut {x1,y1,x2,y2}`，沿直线把所选图形分成两半 |
| 外观 | `stroke`、`fill`（`none` 表示无填充）、`width`、`font`、`italic`、`size`、`flip`、`mode: text|formula` |
| 元件参数 | `height`（圆柱）、`cap`、`opening`（环形微元）、`expression/xmin/xmax`（函数曲线） |
| 画布 | `new`、`save {path}`、`open {path}`（绝对路径）、`export {path, scope, dpi}` |
| 历史 | `undo`、`redo` |
| 批量 | `batch {commands:[…]}`，原子：失败整批回滚并返回 `index` |

`export.scope`：`all`（整块画板）/ `selection`（选区包围盒）/ `content`（所有内容包围盒）；格式由扩展名决定，`dpi` 只影响位图。

## 3. 示例

```json
{"op":"batch","commands":[
  {"op":"add","id":"prism","type":"三棱镜","x":200,"y":140,"size":4.2},
  {"op":"add","id":"caption","type":"text","x":200,"y":430,"text":"色散","size":24},
  {"op":"add","id":"formula","type":"formula","x":560,"y":240,"text":"n=\\frac{c}{v}","size":26}
]}
```

## 4. 错误码

所有失败都带 `error` 字符串（中文），批量额外带 `index`：`unknown id`、`duplicate id`、`size outside 0.1..9`、`absolute path required`、`切割线没有穿过所选图形` 等。
