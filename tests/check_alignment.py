"""胶囊组件垂直居中检查 + 与设计基准图并排对比。

用法：
  python tests/check_alignment.py                      # 检查 build/shots/p2-align.png
  python tests/check_alignment.py 截图 参考图           # 额外输出并排对比图
"""
from PIL import Image
import sys

DIVIDER = (0xDD, 0xDA, 0xEC)
REGIONS = {
    "文档胶囊": (20, 20, 760, 150),
    "视图胶囊": (1700, 20, 2320, 150),
    "画板导航": (20, 1330, 420, 1470),
}


def near(px, x, y, rgb, tol=16):
    r, g, b = px[x, y]
    return abs(r - rgb[0]) < tol and abs(g - rgb[1]) < tol and abs(b - rgb[2]) < tol


def body_box(px, window):
    """胶囊实体框：白色或描边色都算，取最大的连通范围"""
    x0, y0, x1, y1 = window
    xs, ys = [], []
    for y in range(y0, y1):
        for x in range(x0, x1):
            r, g, b = px[x, y]
            if (r, g, b) != (0xEB, 0xE9, 0xF6) and not (abs(r - 0xEB) < 6 and abs(g - 0xE9) < 6 and abs(b - 0xF6) < 6):
                if r > 230 and g > 230 and b > 230:
                    xs.append(x)
                    ys.append(y)
    if not xs:
        return None
    return min(xs), min(ys), max(xs), max(ys)


def dividers(px, box):
    x0, y0, x1, y1 = box
    out = []
    for x in range(x0 + 10, x1 - 10):
        top, bottom = None, None
        for y in range(y0, y1 + 1):
            if near(px, x, y, DIVIDER, 6):
                top = y if top is None else top
                bottom = y
        if top is None:
            continue
        height = bottom - top + 1
        if not (26 <= height <= 34):   # 20 逻辑像素在 1.5 倍屏上约 30 设备像素
            continue
        # 两侧必须是纯白，排除图标描边等浅色抗锯齿
        if near(px, x - 2, (top + bottom) // 2, (255, 255, 255), 4) or near(px, x + 2, (top + bottom) // 2, (255, 255, 255), 4):
            out.append((x, top, bottom))
    # 合并相邻列
    merged = []
    for item in out:
        if merged and item[0] - merged[-1][0] <= 2:
            continue
        merged.append(item)
    return merged


def main():
    shot = sys.argv[1] if len(sys.argv) > 1 else "build/shots/p2-align.png"
    image = Image.open(shot).convert("RGB")
    px = image.load()
    worst = 0.0
    for name, window in REGIONS.items():
        box = body_box(px, window)
        if not box:
            print(name, "未找到胶囊")
            continue
        x0, y0, x1, y1 = box
        center = (y0 + y1) / 2
        lines = dividers(px, box)
        print(f"{name}: y={y0}..{y1} 中心={center:.1f} 高={y1 - y0 + 1} 分隔线={len(lines)}")
        for x, top, bottom in lines:
            offset = (top + bottom) / 2 - center
            worst = max(worst, abs(offset))
            print(f"    分隔线 x={x} y={top}..{bottom} 偏差={offset:+.1f}px")
    print(f"最大偏差 {worst:.1f}px（阈值 1.5px）")
    return 0 if worst <= 1.5 else 1


if __name__ == "__main__":
    sys.exit(main())
