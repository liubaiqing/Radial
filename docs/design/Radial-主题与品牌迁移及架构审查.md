# Radial 主题、品牌迁移与界面依赖审查

2026-12-15 · 基线 Trace 0.3.0，main · fd0f9d8。静态审查，尚未实施迁移。以下行号对应审查时源码。

## 已确认的视觉基线

软件名 Radial，图标采用 [05 三重环](Radial-Purple.png)，三个交织曲面分别代表操作环、元件环、对象环。保持中心圆点及旋向。浅色默认鸢尾，深色默认暮紫。共九套已认可配色，[首批六套](Radial-Themes.svg)与[紫色和黑白对照](Radial-Dusk-Mono.svg)中的鸢尾计一次。下表 ID 为开发建议，颜色来自审阅稿。

|显示名|ID|明暗|工作区|面板|强调色|主文字|
|---|---|---|---|---|---|---|
|鸢尾|iris|浅色默认|#EBE9F6|#FFFFFF|#6441D6|#2A2246|
|暮紫|dusk|深色默认|#171125|#2D2242|#C1A1FF|#F4EEFF|
|松石|lagoon|浅色|#E5F2EE|#FFFFFF|#007E75|#103E40|
|蔷薇|peony|浅色|#F9EAF0|#FFFFFF|#B6275B|#481C33|
|白纸|paper|浅色|#EDEDED|#FFFFFF|#161616|#161616|
|极夜|aurora|深色|#101429|#202640|#66E1EB|#EDF4FF|
|琥珀|ember|深色|#211B20|#33292D|#FFA566|#FFEFEB|
|深海|cobalt|深色|#0C1528|#172640|#72ADFF|#E8F2FF|
|墨黑|ink|深色|#111111|#282828|#F5F5F5|#F5F5F5|

对照稿中的轮盘圆点和 R + R 为示意。实际保留工具图标、编号、出入口、进度及轻点一次再长按 R 的元件环操作。九套配色不自动扩展为十八套。

## 现有依赖和改造边界

|路径|实证与影响|建议|
|---|---|---|
|文档核心|src/core 包含 Document、Item、图层实现，未见对 QQuick 或 qmlapi 的直接引入。src/cli/server.cpp 的常规命令与界面共用 Backend::command，见 backend.cpp:624。|保留文档和命令执行层。窗口启动依赖仍在，不能据此宣称已有无界面 CLI。|
|创建副本|Main.qml:126、1126、1509 和 StylePanel.qml:274 分别传入 copy 与偏移 16、16。Main.qml:124 的快捷键 copy 却对应 clipCopy。对象环新增未知动作还会进入 layer 分支。|区分 selection.duplicate 和 clipboard.copy，前者集中给默认偏移，后者只写剪贴板。保留旧协议名和显式偏移。未知动作明确拒绝。|
|属性修改|StylePanel.qml:34 在界面先 list 再筛选与组装 batch。拖值预览已有 beginPropertyAdjustment、previewPropertyAdjustment、finishPropertyAdjustment。|把选择范围和批处理移入共享编辑入口，表单只传字段。一次拖动一次撤销，取消恢复原值。|
|设置和 CLI|server.cpp:119–134 通过字符串调用窗口 cliWorkspace，Main.qml:146 起负责 view、settings、shortcuts、tool、ring。设置范围在 Main 与 PreferencesDialog.qml:139、150、383、393 各写一次。|让界面与 CLI 读取同一份设置定义和校验。视图、工具和轮盘用工作区控制器。截图、控件检查、模拟输入仍交给窗口。|
|轮盘|RingHost.qml:311 分发曲线、对象、元件和工具，Main.qml:1500 继续解释动作。|保留命中、展开、动效在 QML。工具 ID、可用条件和执行共用，提示系统读取同一状态，避免检查中文标签。|
|绘制与拖动|boarditem.cpp:532 起画文档及选框，973、1018 处理输入，1071、1082 直接改选择、写历史，1115 又走 cut 命令。|保留鼠标捕获、坐标转换和绘制。分步抽离拖动开始、预览、提交、取消，仅在提交时写历史。逐帧预览不走 JSON 命令。|
|主题|Theme.qml 是单例但颜色固定。排除它后，24 个 QML 文件含十六进制颜色字面量，包含作品色板和示例。Ring.qml:137、203、288 等直接指定颜色，boarditem.cpp:560–773 也有固定色。|按用途分类后迁移。复查可用命令为 rg -l '#[A-Fa-f0-9]{6}' qml -g '!Theme.qml'。文件数不等于缺陷数。|

## 建议开发顺序与验收

1. **锁定现有行为。** 在 tests/live_cli.py 和现有窗口自测补齐创建副本、复制到剪贴板、非法设置不落盘、预览取消用例。覆盖快捷键、对象环、属性栏和 CLI，核对对象数、位置和撤销结果。移除或隐藏某个入口后其余入口仍可用。
2. **先做主题切换这一条完整路径。** 建议设置 → 外观中提供跟随系统和手选主题，首次跟随系统，手选优先。跟随模式随系统明暗选择鸢尾或暮紫。未知存储值回退默认，CLI 非法值明确报错并保留旧值。复用 settings get/set，建议字段 theme 取 system 或表中 ID，另返回只读 effectiveTheme。设置属于用户，不进入工程历史。
3. **完善颜色角色。** Theme.qml 保留现有访问形式，增加强调底上的文字、悬停、焦点、禁用、警告、选框、控制柄、参考线和原点色。深色主题的亮按钮搭配暗字。将界面辅助色传入 BoardItem 并请求重绘。分开工作区、作品预览底和导出背景。不要反转作品，黑色线条在深色环境下仍需可辨，建议保留中性浅色作品预览选项。切换时不丢选区、缩放和未完成曲线，不增加撤销记录或脏标记。检查九套主题下打开中的弹窗、二级环、输入框和裁切预览。相同工程切换前后比对 SVG 图元、透明 PNG 像素和 PDF 渲染结果。
4. **统一操作。** 先迁移创建副本与剪贴板，再迁移属性批量提交、工具切换和工作区命令。快捷键、菜单、轮盘及提示共用动作标识、可用状态和执行入口。保留临时焦点与悬停在视图。每迁一项验证旧 CLI 协议。避免先搭建全局事件总线。
5. **发布品牌。** 先完成下一节的兼容检查，再切换安装产物。用全新用户目录和含旧数据的隔离目录各跑一次升级、重启和旧客户端连接。

## Trace → Radial 发布清单

- [ ] 集中产品显示名。覆盖 Main.qml:14、DocPill.qml:36 的 spline 占位标志、backend.cpp 的应用信息与提示、帮助、示例说明、发布说明和截图。历史审阅稿保留原名。
- [ ] 从 [独立 SVG 包](Radial-Purple-SVG.zip) 中取 05。输出多尺寸 ICO，检查 16、24、32、48、64、128、256 px。检查 Windows EXE 资源、Qt 窗口、任务栏、快捷方式和应用内图标。建议系统图标固定鸢尾，应用内标志随主题。
- [ ] CMakeLists.txt:77、build.ps1:26–27、trace.cjs:16–18 和测试里的可执行文件路径同步迁移到 Radial.exe。新旧 CLI 启动器应连接同一个运行实例。检查干净发布目录，避免残留旧程序。
- [ ] src/main.cpp:72–73 的应用名与组织名影响设置位置。Main.qml:23 使用 Settings，backend.cpp:165 使用 AppLocalDataLocation/draft.trace。建议首版保留旧内部存储标识，单独设置展示名。若迁移目录，仅在目标缺失时导入，校验后保留原件，重复启动不覆盖新数据。核验快捷键、最近工程、导出配置、用户草稿和 SCISKETCH_DATA_DIR。
- [ ] 优先保留 .trace 读写、trace.cmd、Trace.Editor 管道、SCISKETCH_PIPE 覆盖和 QML 模块 URI Trace。对外另提供 radial 命令。发布前核验旧工程打开、另存、再打开，旧脚本和新脚本互通。变更扩展名或协议需单独决定。

## 工程实践依据

- [Qt Quick Action](https://doc.qt.io/qt-6/qml-qtquick-controls-action.html) 支持不同界面入口共享动作与状态。可用于标准控件，自绘轮盘绑定同一执行入口。
- [VS Code Commands](https://code.visualstudio.com/api/extension-guides/command) 将命令标识和触发方式分离。[Theme Color](https://code.visualstudio.com/api/references/theme-color) 按界面角色定义颜色。
- [Qt Settings](https://doc.qt.io/qt-6/qml-qtcore-settings.html) 与 [QSettings](https://doc.qt.io/qt-6/qsettings.html) 说明设置持久化及应用标识对查找位置的影响。
