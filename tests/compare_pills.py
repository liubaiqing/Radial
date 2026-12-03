from PIL import Image

ref = Image.open(r"docs/design/随手环-新版工作区.png").convert("RGB")
ours = Image.open(r"build/shots/p2-align.png").convert("RGB")

# 参考图与实机截图都取顶部 1/5 区域，等宽缩放后上下拼接
def top(img, frac):
    return img.crop((0, 0, img.width, int(img.height * frac)))

a = top(ref, 0.145); b = top(ours, 0.145)
width = 1400
a = a.resize((width, int(a.height * width / a.width)), Image.LANCZOS)
b = b.resize((width, int(b.height * width / b.width)), Image.LANCZOS)
gap = 12
canvas = Image.new("RGB", (width, a.height + b.height + gap), (255, 255, 255))
canvas.paste(a, (0, 0)); canvas.paste(b, (0, a.height + gap))
canvas.save(r"build/shots/compare-top.png")
print(canvas.size)
