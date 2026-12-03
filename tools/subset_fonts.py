"""把 Noto Sans SC 静态实例子集化为可分发的 UI 字体。

字符集：ASCII / Latin-1 / 通用标点 / 箭头 / CJK 标点 / 全角 / GB2312 全字
（GB2312 覆盖 6763 汉字 + 682 符号，保证用户输入的图注不会缺字）

用法：python tools/subset_fonts.py [源字体目录]
输出：assets/fonts/NotoSansSC-Regular.ttf、NotoSansSC-Bold.ttf
"""
from pathlib import Path
import sys

from fontTools import subset
from fontTools.ttLib import TTFont

ROOT = Path(__file__).resolve().parents[1]
OUT_DIR = ROOT / "assets" / "fonts"
DEFAULT_SRC = ROOT / "build" / "fonts-src" / "Noto-Sans-SC-Bold.zip"

SOURCES = [
    ("NotoSansSC-6.ttf", "NotoSansSC-Regular.ttf", "Regular", 400),
    ("Noto-Sans-SC-Bold-2.ttf", "NotoSansSC-Bold.ttf", "Bold", 700),
]


def charset():
    codes = set()
    for start, end in [(0x20, 0x7F), (0xA0, 0x100), (0x2000, 0x2070), (0x20A0, 0x20B0),
                       (0x2190, 0x21A0), (0x2200, 0x2210), (0x2260, 0x2268),
                       (0x25A0, 0x25C0), (0x3000, 0x3040), (0xFF00, 0xFFF0)]:
        codes.update(range(start, end))
    for high in range(0xA1, 0xFA):
        for low in range(0xA1, 0xFF):
            try:
                codes.add(ord(bytes([high, low]).decode("gb2312")))
            except UnicodeDecodeError:
                pass
    return codes


def rename(font, family, style, weight):
    name = font["name"]
    full = f"{family} {style}" if style != "Regular" else family
    for record in list(name.names):
        if record.nameID in (1, 2, 4, 6, 16, 17):
            name.removeNames(nameID=record.nameID)
    for name_id, value in [(1, family), (2, style), (4, full), (6, full), (16, family), (17, style)]:
        name.setName(value, name_id, 3, 1, 0x409)
        name.setName(value, name_id, 1, 0, 0)
    font["OS/2"].usWeightClass = weight
    if weight >= 700:
        font["OS/2"].fsSelection = (font["OS/2"].fsSelection & ~0x40) | 0x20
        font["head"].macStyle |= 0x01
    else:
        font["OS/2"].fsSelection = (font["OS/2"].fsSelection & ~0x20) | 0x40
        font["head"].macStyle &= ~0x01


def main():
    src_dir = Path(sys.argv[1]) if len(sys.argv) > 1 else DEFAULT_SRC
    codes = charset()
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    for source_name, target_name, style, weight in SOURCES:
        source = src_dir / source_name
        if not source.exists():
            raise SystemExit(f"缺少源字体：{source}")
        options = subset.Options()
        options.layout_features = ["*"]
        options.name_IDs = ["*"]
        options.name_legacy = True
        options.notdef_outline = True
        options.recalc_bounds = True
        options.drop_tables += ["DSIG"]
        font = subset.load_font(str(source), options)
        subsetter = subset.Subsetter(options=options)
        subsetter.populate(unicodes=codes)
        subsetter.subset(font)
        rename(font, "Noto Sans SC", style, weight)
        target = OUT_DIR / target_name
        subset.save_font(font, str(target), options)
        print(f"{target.name}: {target.stat().st_size / 1048576:.2f} MB")


if __name__ == "__main__":
    main()
