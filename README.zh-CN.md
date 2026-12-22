<p align="center">
  <img src="assets/branding/radial.svg" width="104" height="104" alt="Radial">
</p>
<h1 align="center">Radial</h1>

[English](README.md) · [设计资料](docs/design/README.md) · [许可证](LICENSE)

Radial 是一款面向 Windows 的科研矢量绘图软件。你可以直接组合物理、数学和化学元件，用曲线、箭头和 LaTeX 公式补充细节。一个工程可以管理多个无限画板，方便把同一课题的不同示意图放在一起。

![鸢尾主题下的棱镜色散示意图与路径属性栏](docs/screenshots/optics.png)

**光学插图 · 鸢尾主题**　选中棱镜轮廓后，可在右侧调整位置、尺寸、描边和填充。光路和文字也可以单独编辑。

## 工作区实景

### 在画布上调用科研元件

![暮紫主题下的化学元件环、芳环示意图和图层列表](docs/screenshots/chemistry.png)

轻点一次 R，再按住 R，切换到「化学」即可浏览元件。右侧图层列表用于调整叠放顺序、锁定或隐藏对象。暮紫主题下，画布依然保持白色。

### 细调曲线

![松石主题下的三次贝塞尔曲线与节点编辑](docs/screenshots/bezier.png)

按 Tab 进入分段微调，选择锚点后可在右侧输入坐标，或切换尖角、平滑和对称节点。图中的网格是绘图辅助，不会出现在导出文件中。

## 画第一张图

1. 按 **Ctrl+K** 搜索元件，在画布上放置。也可以轻点一次 **R**，第二次按住，打开元件环。
2. 选择直线、箭头或曲线，绘制完成后按 **Enter** 或单击右键。按 **Tab** 切换通用粗调和分段微调。
3. 在侧栏调整描边、填充和图层。导出时可按内容裁切、框选范围或仅导出选中对象，支持 SVG、PDF、PNG 和 JPG。

| 轮盘 | 操作 | 用途 |
| --- | --- | --- |
| 操作环 | 长按 R | 选择、切割、文字 |
| 元件环 | 轻点一次 R，再长按 R | 绘制路径、调用科研元件 |
| 对象环 | 连点两次 R，再长按 R | 调整选中对象 |

指向扇区后松开 R 即可选择。点击底部胶囊可让轮盘常驻，按 Esc 收起。新工程使用 `.radial`，兼容旧版 `.trace` 工程。

## 从源码构建

在 Windows x64 上安装 Qt 6.8.3 的 MinGW 64 位套件和配套的 MinGW 13.1，并将 CMake 3.21 或更高版本、Ninja、Node.js 和 npm 加入 PATH。在仓库根目录打开 PowerShell，按实际安装位置调整 Qt 路径。

```powershell
npm ci
.\build.ps1 -QtRoot "C:\Qt\6.8.3\mingw_64"
.\release\Radial.exe
```

运行时保留同目录的 Qt 库和资源。公式渲染使用工程根目录中的 MathJax 依赖。单独移动 release 目录前，先复制 package.json 和 package-lock.json 到该目录，再运行 `npm --prefix release ci --omit=dev`。

## 用 CLI 操作当前工程

启动 Radial 后，在仓库根目录运行以下命令，查看可用命令和当前工程状态。

```powershell
.\release\radial.cmd help
.\release\radial.cmd info
```

编辑命令会直接修改桌面上打开的工程。建议使用单独的工程试验。收到 `USER_BUSY` 后，等待用户完成编辑，再重新读取状态。

## 技术文档
| 要找的内容 | 入口 |
|---|---|
| 工作区、快捷键、三环、图层与实时交互 | [产品与交互规范](docs/01-产品与交互规范.md) |
| 模块职责、工程 JSON、坐标、渲染、历史与恢复 | [架构与数据模型](docs/02-架构与数据模型.md) |
| 命名管道、命令、参数与返回值 | [CLI 协议手册](docs/03-CLI协议手册.md) |
| 环境、发布包、测试、调试、已知限制 | [构建与验收](docs/04-构建与验收.md) |
| 色彩、字体、共享控件与界面审查 | [界面风格与组件规范](docs/05-界面风格与组件规范.md) |
| 整体与分段编辑、描边、四类曲线、文件兼容 | [线与节点编辑](docs/06-线与节点编辑.md) |
| 右下角提示、输入与操作反馈 | [全局情境操作提示](docs/08-全局情境操作提示.md) |
| 架构升级、验证记录与剩余边界 | [Radial Architecture 1.0](docs/07-Radial第一次正式架构升级.md) |
| 早期桌面版本的问题与修复记录 | [桌面审查记录](docs/桌面审查与修复.md) |

[设计资料索引](docs/design/README.md)包含早期原型和待开发方案，具体功能以当前实现为准。

## 许可证

本项目原创内容采用 [MIT + NO CLAUDE（MITNC-1.0）](LICENSE)，适用范围和排除条款见[上游协议](https://github.com/the-shop/mitnc)。第三方材料保留各自许可，随附字体的许可文件见[字体目录](assets/fonts/)。
