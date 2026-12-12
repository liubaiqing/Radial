"""把设计原型内嵌的 Lucide 图标符号转成 QtQuick Shape 可用的路径表。

输入：docs/design/随手环-R键交互原型.html 里 <symbol id="i-xxx">…</symbol>
输出：qml/IconData.js  ->  { "mouse-pointer-2": "M…Z", … }
circle / rect / line / polyline / polygon 会被换算成等价 path 数据。
"""
from pathlib import Path
import json
import math
import re

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "docs/design/随手环-R键交互原型.html"
LAYER_SOURCE = ROOT / "docs/design/图层与全窗口画布原型.html"
LAYER_ICONS = {"sidebar-hide", "sidebar-show", "lock", "unlock", "eye", "eye-off",
               "expand-all", "collapse-all", "folder", "folder-open", "grip"}
OUTPUT = ROOT / "qml/IconData.js"


def num(value, default=0.0):
    if value is None:
        return default
    return float(str(value).strip().rstrip("px"))


def circle(cx, cy, r):
    return (f"M{cx - r} {cy}a{r} {r} 0 1 0 {2 * r} 0a{r} {r} 0 1 0 {-2 * r} 0Z")


def rect(x, y, w, h, rx=0.0):
    rx = min(rx, w / 2, h / 2)
    if rx <= 0:
        return f"M{x} {y}h{w}v{h}h{-w}Z"
    return (f"M{x + rx} {y}h{w - 2 * rx}a{rx} {rx} 0 0 1 {rx} {rx}"
            f"v{h - 2 * rx}a{rx} {rx} 0 0 1 {-rx} {rx}h{-(w - 2 * rx)}"
            f"a{rx} {rx} 0 0 1 {-rx} {-rx}v{-(h - 2 * rx)}"
            f"a{rx} {rx} 0 0 1 {rx} {-rx}Z")


def line(x1, y1, x2, y2):
    return f"M{x1} {y1}L{x2} {y2}"


def polygon(points, close):
    pairs = re.findall(r"-?[\d.]+", points)
    coords = [(num(pairs[i]), num(pairs[i + 1])) for i in range(0, len(pairs) - 1, 2)]
    if not coords:
        return ""
    body = "M" + "L".join(f"{x} {y}" for x, y in coords)
    return body + ("Z" if close else "")


EXTRA = {
    "fit-window": "M4 3.5h16a2 2 0 0 1 2 2v13a2 2 0 0 1-2 2H4a2 2 0 0 1-2-2v-13a2 2 0 0 1 2-2ZM2 8h20M5 5.8h.2M8 5.8h.2M7 17l10-6M12.5 11H17v4M7 13v4h4.5",
    "canvas-origin": circle(12,12,7.5)+" M12 1.5v5M12 17.5v5M1.5 12h5M17.5 12h5 "+circle(12,12,1.5),
    "smart-guides": "M12 1v2M12 6v1M12 17v1M12 21v2M1 12h2M6 12h1M17 12h1M21 12h2M12 8.5 15.5 12 12 15.5 8.5 12Z",
    "trash": "M3 6h18M5 6l1 14h12l1-14M9 6V4h6v2M10 10v6M14 10v6",
    "file": "M6 3h8l4 4v14H6z M14 3v5h4",
    "file-plus": "M6 3h8l4 4v14H6z M14 3v5h4 M9 14h6 M12 11v6",
    "folder-open": "M3 19V6a2 2 0 0 1 2-2h4l2 2h7a2 2 0 0 1 2 2v3 M3 19l3-8h15l-3 8z",
    "clock": "M12 3a9 9 0 1 1 0 18 9 9 0 0 1 0-18z M12 7v5l3 2",
    "save": "M4 4h13l3 3v13H4z M8 4v6h8V4 M8 20v-6h8v6",
    "save-as": "M15 20H4V4h13l3 3v4 M8 4v6h8V4 M8 20v-6h5 M16 15l4 3-4 3 M20 18h-6",
    "menu": "M4 6h16M4 12h16M4 18h16",
    "chevron-down": "m6 9 6 6 6-6",
    "x": "M18 6 6 18M6 6l12 12",
    "minimize": "M5 12h14",
    "maximize": "M5 5h14v14H5Z",
    "share": "M4 12v7a1 1 0 0 0 1 1h14a1 1 0 0 0 1-1v-7M12 3v12M7 8l5-5 5 5",
    "rotate-ccw": "M3 12a9 9 0 1 0 3-6.7M3 4v5h5",
    "check": "M20 6 9 17 5 12",
    "fullscreen": "M8 3H5a2 2 0 0 0-2 2v3M21 8V5a2 2 0 0 0-2-2h-3M3 16v3a2 2 0 0 0 2 2h3M16 21h3a2 2 0 0 0 2-2v-3",
}

CONVERTERS = {
    "path": lambda a: a.get("d", ""),
    "circle": lambda a: circle(num(a.get("cx")), num(a.get("cy")), num(a.get("r"))),
    "rect": lambda a: rect(num(a.get("x")), num(a.get("y")), num(a.get("width")),
                           num(a.get("height")), num(a.get("rx"))),
    "line": lambda a: line(num(a.get("x1")), num(a.get("y1")), num(a.get("x2")), num(a.get("y2"))),
    "polyline": lambda a: polygon(a.get("points", ""), False),
    "polygon": lambda a: polygon(a.get("points", ""), True),
}


def attrs(chunk):
    return {k: v for k, v in re.findall(r'([a-zA-Z-]+)="([^"]*)"', chunk)}


def collect(icons, source, prefix, names=None):
    html = source.read_text(encoding="utf-8")
    for symbol in re.finditer(r'<symbol id="' + prefix + r'([^"]+)"[^>]*>(.*?)</symbol>', html, re.S):
        name, body = symbol.group(1), symbol.group(2)
        if names is not None and name not in names:
            continue
        parts = []
        for tag in re.finditer(r"<(path|circle|rect|line|polyline|polygon)\b([^>]*)>", body):
            convert = CONVERTERS.get(tag.group(1))
            if not convert:
                continue
            data = convert(attrs(tag.group(2)))
            if data:
                parts.append(data)
        if parts:
            icons[name] = " ".join(parts)


def main():
    icons = dict(EXTRA)
    icons["chevron-right"] = "m9 6 6 6-6 6"
    collect(icons, SOURCE, "i-")
    collect(icons, LAYER_SOURCE, "", LAYER_ICONS)
    OUTPUT.write_text(
        ".pragma library\n"
        "// 由 tools/extract_icons.py 生成。来源：docs/design 中的随手环与图层原型。\n"
        "var IconData = " + json.dumps(icons, ensure_ascii=False, separators=(",", ":")) + "\n",
        encoding="utf-8")
    print(f"exported {len(icons)} icons -> {OUTPUT.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
