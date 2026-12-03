# 迹线 Trace

以「随手环」为核心的科研矢量绘图桌面软件——按住 R 展开环，移向扇区，松键执行。

- 技术栈：Qt 6.8.3（Quick / QML 前端）+ C++ 文档引擎 + 本地 MathJax 公式服务
- 平台：Windows 离线运行，无需 TeX、无需联网
- 核心理念：默认界面只有画板、浮动工具栏与右侧三行手势提示；三个环仅在按键触发后于指针旁出现，松键即收起

## 快速开始

```powershell
powershell -ExecutionPolicy Bypass -File tools/fetch_qt.ps1   # 一次性预置 Qt / CMake / Ninja
powershell -ExecutionPolicy Bypass -File build.ps1            # 构建到 release/
.\release\Trace.exe
```

## 文档

| 文档 | 内容 |
|---|---|
| [docs/01-产品与交互规范.md](docs/01-产品与交互规范.md) | 界面结构、视觉语言、R 键手势、扇区定义、编辑行为 |
| [docs/02-架构与数据模型.md](docs/02-架构与数据模型.md) | 前后端分层、Item 数据模型、绘制与导出链路 |
| [docs/03-CLI协议手册.md](docs/03-CLI协议手册.md) | 命名管道命令全集与字段说明 |
| [docs/04-构建与验收.md](docs/04-构建与验收.md) | 构建步骤、测试与验收标准 |

设计基准资产见 `docs/design/`，由 `docs/design` 同步而来（规范、原型 HTML、三张参考图）。
