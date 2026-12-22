<p align="center">
  <img src="assets/branding/radial.svg" width="104" height="104" alt="Radial">
</p>
<h1 align="center">Radial</h1>

[简体中文](README.zh-CN.md) · [Design archive](docs/design/README.md) · [License](LICENSE)

Radial is a Windows vector editor for scientific figures. Combine reusable physics, mathematics and chemistry components with editable paths and LaTeX labels. Keep related diagrams on separate infinite boards in one project.

![Prism dispersion diagram with the selected path and its properties in the Iris theme](docs/screenshots/optics.png)

**Optics · Iris theme** — Select the prism outline to adjust its position, dimensions, stroke and fill. The rays and labels are separate editable objects.

## Inside the editor

### Place scientific components

![Aromatic ring, chemistry component menu and layer list in the Dusk theme](docs/screenshots/chemistry.png)

Tap R once, then hold R and choose Chemistry to browse components on the canvas. Use the Layers tab to reorder, lock or hide objects. The canvas stays white even in the Dusk theme.

### Refine a curve

![Cubic Bézier curve and node controls in the Lagoon theme](docs/screenshots/bezier.png)

Press Tab to edit individual segments. Select an anchor to set its coordinates or switch between corner, smooth and symmetric nodes. The grid is a drawing aid and stays out of the exported figure.

## Draw a figure

1. Press **Ctrl+K** to find a component, then place it on the canvas. For a drawing tool, tap **R** once and hold it on the next press.
2. Choose a line, arrow or curve. Add points and press **Enter** or right-click to finish. Press **Tab** to switch between whole-object and segment editing.
3. Adjust stroke, fill and layers in the sidebar. Export the whole drawing, a rectangle or selected objects as SVG, PDF, PNG or JPG.

| Ring | Gesture | Use |
| --- | --- | --- |
| Tools | Hold R | Select, cut or add text |
| Components | Tap R once, then hold R | Draw paths or browse scientific components |
| Objects | Tap R twice, then hold R | Modify the selection |

Move toward a sector and release R to choose it. You can also click a ring in the bottom bar to keep it open. Press Esc to dismiss it. Projects use `.radial`. Older `.trace` projects are supported.

## Build on Windows x64

Install Qt 6.8.3 for MinGW 64-bit and its matching MinGW 13.1 toolchain. Put CMake 3.21+, Ninja and Node.js with npm on PATH. Run these commands from the repository root in PowerShell, adjusting the Qt path to your installation.

```powershell
npm ci
.\build.ps1 -QtRoot "C:\Qt\6.8.3\mingw_64"
.\release\Radial.exe
```

Keep the deployed Qt libraries and assets beside the executable. Formula rendering uses MathJax from the project’s Node dependencies. Before moving the release directory elsewhere, copy both package manifests into it and run `npm --prefix release ci --omit=dev`.

## Automate the open project

With Radial running, use the local CLI from the project root.

```powershell
.\release\radial.cmd help
.\release\radial.cmd info
```

Editing commands change the **live desktop project**. Use a separate project for experiments. If the editor replies `USER_BUSY`, wait for the edit to finish and read the state again before making changes.

## Documentation

The technical guides are in Chinese. Start with [interaction](docs/01-产品与交互规范.md), [architecture](docs/07-Radial第一次正式架构升级.md), [CLI protocol](docs/03-CLI协议手册.md) or [build and verification](docs/04-构建与验收.md). The design archive includes proposals and earlier prototypes.

## License

Original project material is licensed under [MIT + NO CLAUDE (MITNC-1.0)](LICENSE), with exclusions defined in the [upstream text](https://github.com/the-shop/mitnc). Third-party materials retain their own terms. See the [bundled font licenses](assets/fonts/).
