"""生成 examples/*.trace 示例工程（参数可复现）。"""
from pathlib import Path
import json

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "examples"
OUT.mkdir(exist_ok=True)

INK = "#233454"
FILL = "#DDF4FA"
SPECTRUM = ["#8250CE", "#2696E3", "#23BE8A", "#F4CC22", "#FF8F25", "#F24454"]


def text(x, y, value, size=20, font="sans", italic=False, color=INK, stroke=None):
    item = {"type": "text", "x": x, "y": y, "text": value, "size": size, "font": font,
            "stroke": stroke or color}
    if italic:
        item["italic"] = True
    return item


def symbol(name, x, y, size=1.0, stroke=INK, fill="#00000000", width=1.6):
    return {"type": name, "x": x, "y": y, "size": size, "stroke": stroke,
            "fill": fill, "width": width}


def arrow(x, y, dx, dy, color=INK, width=2.0):
    return {"type": "arrow", "x": x, "y": y, "points": [[0, 0], [dx, dy]],
            "stroke": color, "width": width}


def rect(x, y, w, h, fill, stroke=None, width=0):
    return {"type": "rect", "x": x, "y": y, "w": w, "h": h,
            "fill": fill, "stroke": stroke or fill, "width": width}


def board(items):
    return {"version": 2, "board": {"w": 900, "h": 520}, "artboards": [], "items": items}


def prism_dispersion():
    items = [
        text(44, 40, "FIG. 03     ────     GEOMETRICAL OPTICS", 12, "mono"),
        text(42, 101, "Dispersion of light", 54, "serif"),
        text(728, 39, "PRISM  /  01", 13, "mono"),
        rect(85, 265, 325, 8, "#F1F9FF", "#8EA7BB", 1),
        symbol("三棱镜", 335, 150, 4.5, "#344763", "#D9EFF6", 1.7),
    ]
    for i, color in enumerate(SPECTRUM):
        items.append(arrow(500, 262 + i * 22, 300, 27 + i * 22, color, 6))
    items += [
        text(86, 244, "White light", 20, "serif", True),
        text(385, 415, "Glass prism", 19, "serif", True),
        text(760, 285, "Red", 16, "sans", False, SPECTRUM[-1]),
        text(752, 445, "Violet", 16, "sans", False, SPECTRUM[0]),
        rect(43, 456, 814, 1, "#CBD2DC"),
        text(43, 480, "VISIBLE SPECTRUM", 12, "mono"),
        text(500, 480, "400 nm", 12, "mono"),
        text(790, 480, "700 nm", 12, "mono"),
    ]
    for i, color in enumerate(reversed(SPECTRUM)):
        items.append(rect(560 + 36 * i, 470, 36, 8, color))
    return board(items)


def lens_optics():
    items = [
        text(48, 46, "LENS  /  RAY TRACING", 12, "mono"),
        text(46, 100, "Converging lens", 40, "serif"),
        symbol("凸透镜", 400, 200, 3.6, "#334562", "#CDEAF4", 2),
        text(120, 452, "f", 22, "serif", True),
        text(760, 452, "f", 22, "serif", True),
    ]
    for dy in (-90, -45, 0):
        items.append(arrow(150, 330 + dy * 0.2, 200, dy * 0.2, "#8A809A", 1.6))
    items += [
        arrow(590, 300, 180, -60, INK, 2),
        arrow(590, 300, 180, 0, INK, 2),
        arrow(590, 300, 180, 60, INK, 2),
        rect(150, 448, 600, 1, "#CBD2DC"),
    ]
    return board(items)


def incline_forces():
    return board([
        text(48, 46, "MECHANICS  /  FREE BODY", 12, "mono"),
        text(46, 100, "Block on an incline", 36, "serif"),
        symbol("斜面", 260, 180, 4.0, "#34435E", "#00000000", 2),
        arrow(430, 300, 160, 0, "#CE425D", 2.4),
        arrow(430, 300, 0, 150, "#2F7FBF", 2.4),
        arrow(430, 300, -110, 110, "#3E9E72", 2.4),
        text(600, 292, "N", 18, "serif", True, "#2F7FBF"),
        text(438, 470, "G", 18, "serif", True, "#CE425D"),
        text(300, 430, "f", 18, "serif", True, "#3E9E72"),
    ])


def reflux():
    return board([
        text(48, 46, "CHEMISTRY  /  APPARATUS", 12, "mono"),
        text(46, 100, "Reflux setup", 36, "serif"),
        symbol("烧瓶", 250, 230, 3.6, "#34435E", "#00000000", 1.8),
        symbol("冷凝管", 470, 150, 3.0, "#34435E", "#00000000", 1.8),
        {"type": "path", "x": 340, "y": 250, "points": [[0, 0], [90, -60], [130, -120]],
         "stroke": "#8A809A", "width": 1.6},
        text(240, 470, "round-bottom flask", 13, "mono"),
        text(470, 470, "condenser", 13, "mono"),
    ])


def aromatic():
    return board([
        text(48, 46, "CHEMISTRY  /  AROMATIC", 12, "mono"),
        text(46, 100, "Electrophilic substitution", 32, "serif"),
        symbol("苯环", 250, 200, 4.2, "#34435E", "#00000000", 1.8),
        symbol("弯箭", 430, 240, 2.6, "#8660CE", "#00000000", 2),
        text(250, 430, "C6H6", 20, "mono"),
    ])


def function_foot():
    return board([
        text(48, 46, "MATH  /  FUNCTION", 12, "mono"),
        text(46, 100, "Tangent and foot", 34, "serif"),
        symbol("坐标轴", 250, 170, 4.0, "#34435E", "#00000000", 2),
        {"type": "path", "x": 300, "y": 380,
         "points": [[0, 0], [70, -60], [150, -120], [220, -60]],
         "stroke": "#8660CE", "width": 2.4},
        {"type": "path", "x": 300, "y": 380, "points": [[120, -100], [120, 0]],
         "stroke": "#8A809A", "width": 1.2},
        text(420, 470, "y = f(x)", 18, "serif", True),
    ])


def textbook_arrows():
    return board([
        text(48, 46, "GEOMETRY  /  PLATE", 12, "mono"),
        text(46, 100, "Arrows and crescent", 34, "serif"),
        symbol("月牙", 120, 200, 4.0, "#34435E", "#00000000", 1.8),
        symbol("单向箭头", 330, 250, 3.0, "#34435E", "#00000000", 1.8),
        symbol("双向箭头", 520, 250, 3.0, "#34435E", "#00000000", 1.8),
        symbol("虚线", 330, 420, 3.0, "#8A809A", "#00000000", 1.4),
    ])


EXAMPLES = {
    "01-棱镜色散": prism_dispersion,
    "02-透镜光路": lens_optics,
    "03-斜面受力": incline_forces,
    "04-回流装置": reflux,
    "05-芳环反应示意": aromatic,
    "06-函数与垂足": function_foot,
    "07-教材箭头与月牙": textbook_arrows,
}


def main():
    for name, build in EXAMPLES.items():
        path = OUT / f"{name}.trace"
        path.write_text(json.dumps(build(), ensure_ascii=False, indent=2), encoding="utf8")
        print(f"{path.name}: {len(build()['items'])} 个对象")


if __name__ == "__main__":
    main()
