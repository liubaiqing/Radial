"""按《随手环-界面与交互复刻规范》§2 尺寸表核对实机截图中的控件位置与尺寸。

用法：python tests/check_layout.py [截图路径]
注意：截图必须来自 windows 平台渲染，offscreen 平台无字体，尺寸会失真。
"""
from PIL import Image
import sys

TOLERANCE = 4  # 逻辑像素

# 名称: (期望 x, 期望 y, 期望宽, 期望高, 采样窗口(逻辑坐标), 判定色)
TARGETS = [
    ("文档胶囊", 22, 22, 478, 54, (0, 0, 540, 120), "light"),
    ("视图胶囊", 1104, 22, 323, 54, (1060, 0, 1520, 120), "light"),
    ("左侧辅助栏", 23, 393, 54, 199, (0, 340, 140, 660), "light"),
    ("右侧手势栏", 1354, 346, 202, 294, (1300, 300, 1580, 720), "light"),
    ("底部工具坞", 540, 880, 520, 72, (480, 840, 1120, 990), "dark"),
    ("画板导航", 28, 905, 213, 48, (0, 880, 320, 980), "light"),
    ("快捷键帮助", 1512, 905, 56, 48, (1420, 880, 1600, 980), "light"),
]


def hit(pixel, kind):
    """light 取纯白实体（1 px 描边与抗锯齿不计，尺寸会系统性少 3 px，靠容差吸收）；
    dark 取工具坞深紫底。"""
    r, g, b = pixel
    if kind == "light":
        return r > 248 and g > 248 and b > 248
    return r < 90 and g < 80 and b < 105


def content_box(px, window, scale, kind):
    x0, y0, x1, y1 = [int(v * scale) for v in window]
    x1 = min(x1, px_width - 1)
    y1 = min(y1, px_height - 1)
    xs, ys = [], []
    for y in range(y0, y1):
        for x in range(x0, x1):
            if hit(px[x, y], kind):
                xs.append(x)
                ys.append(y)
    if not xs:
        return None
    return (min(xs) / scale, min(ys) / scale,
            (max(xs) - min(xs) + 1) / scale, (max(ys) - min(ys) + 1) / scale)


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else "build/shots/p2-align.png"
    image = Image.open(path).convert("RGB")
    global px_width, px_height
    px_width, px_height = image.size
    scale = px_width / 1600.0
    px = image.load()
    print(f"截图 {path} {px_width}×{px_height} 缩放 {scale:.2f}×")
    worst = 0.0
    failures = 0
    for name, ex, ey, ew, eh, window, kind in TARGETS:
        box = content_box(px, window, scale, kind)
        if not box:
            print(f"✗ {name}: 采样窗口内未找到控件")
            failures += 1
            continue
        x, y, w, h = box
        dx, dy, dw, dh = abs(x - ex), abs(y - ey), abs(w - ew), abs(h - eh)
        delta = max(dx, dy, dw, dh)
        worst = max(worst, delta)
        ok = delta <= TOLERANCE
        failures += 0 if ok else 1
        print(f"{'✓' if ok else '✗'} {name}: 实测 {w:.0f}×{h:.0f} @ ({x:.0f},{y:.0f}) "
              f"期望 {ew}×{eh} @ ({ex},{ey}) 偏差 {dx:.0f},{dy:.0f},{dw:.0f},{dh:.0f}")
    print(f"最大偏差 {worst:.1f} 逻辑像素（阈值 {TOLERANCE}），失败项 {failures}")
    return 0 if failures == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
