"""make preview：生成 docs/preview.png 和 docs/preview.gif（需要 Pillow）。"""
import pathlib, struct, subprocess, sys
from PIL import Image, ImageDraw, ImageFont

ROOT = pathlib.Path(__file__).resolve().parent.parent
BUILD, DOCS = ROOT / "build", ROOT / "docs"
DOCS.mkdir(exist_ok=True)
W, H, S = 64, 32, 6
FONTS = ["/System/Library/Fonts/STHeiti Medium.ttc", "/System/Library/Fonts/PingFang.ttc"]
font = next(f for f in FONTS if pathlib.Path(f).exists())


def banner(text):
    """和手机网页同样的做法：把文字画成 16 像素高的黑白位图。"""
    f = ImageFont.truetype(font, 15)
    w = int(f.getlength(text)) + 2
    im = Image.new("L", (w, 16))
    ImageDraw.Draw(im).text((1, 8), text, font=f, fill=255, anchor="lm")
    px = im.load()
    cols = [sum((px[x, y] > 110) << y for y in range(16)) for x in range(w)]
    (BUILD / "banner.bin").write_bytes(struct.pack(f"<{w}H", *cols))


def frames(mode):
    raw = subprocess.check_output([BUILD / "preview", BUILD / "banner.bin", mode])
    n = W * H * 3
    return [raw[i:i + n] for i in range(0, len(raw), n)]


def led(raw, s=S):
    im = Image.new("RGB", (W * s, H * s), (8, 8, 10))
    d = ImageDraw.Draw(im)
    for i in range(W * H):
        x, y = i % W * s, i // W * s
        c = tuple(raw[i * 3:i * 3 + 3])
        d.ellipse([x + .5, y + .5, x + s - 1.5, y + s - 1.5], fill=c if any(c) else (22, 22, 26))
    return im


banner("今天也要上墙！Allez!")
names = ["0° 直壁", "25°", "40°", "60°", "-5° 俯壁", "正在调角度", "滚动自定义文字", "传感器断线"]
st = [led(f) for f in frames("still")]
pad, lab = 16, 26
cw, ch = W * S + pad, H * S + pad + lab
sheet = Image.new("RGB", (cw * 2 + pad, ch * 4 + pad), (40, 40, 46))
dr, lf = ImageDraw.Draw(sheet), ImageFont.truetype(font, 17)
for i, (im, nm) in enumerate(zip(st, names)):
    x, y = pad + i % 2 * cw, pad + i // 2 * ch
    dr.text((x, y), nm, font=lf, fill=(235, 235, 235))
    sheet.paste(im, (x, y + lab))
sheet.save(DOCS / "preview.png")
an = [led(f, 5) for f in frames("anim")]
an[0].save(DOCS / "preview.gif", save_all=True, append_images=an[1:], duration=100, loop=0, optimize=True)
print("ok", sheet.size, len(an), "frames")
