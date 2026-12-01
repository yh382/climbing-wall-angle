#!/usr/bin/env python3
"""把 NotoSansSC-Light.otf 渲染成屏幕用的位图字库（4 位灰度，游程压缩），可以一次打几个字号。

用法：python3 -P tools/make_font.py <字体.otf> <输出.bin> 42b 34 150d 170d 96d 24u 160dh（带 d 的只做数字，带 a 的只做英文，带 u 的做英文 + 程序里用到的中文，带 b 的加粗一点，带 h 的大粗）

输出是一个“字库包”（小端）：
  b"YFPK", u32 字库个数 n, 然后 n × (u32 偏移, u32 长度)，每个字库从 4 字节对齐处开始。
单个字库：
  头 16 字节：b"YFNT", u16 版本=2, u16 保留, u32 字数, u8 字号, u8 行高, u8 基线(从行顶算), u8 保留
  索引：字数 × (u32 码位, u32 数据偏移，从这个字库开头算)，按码位排序
  每个字：i8 x 偏移, i8 y 偏移(相对基线，向下为正), u8 宽, u8 高, u8 前进宽度, u8 保留, 然后游程数据：
    0x00–0x7F：连续 (b+1) 个 0 像素
    0x80–0xFF：值 v=(b>>3)&15（1–15）的像素，连续 (b&7)+1 个
  按行优先，一直解到 宽×高 个像素为止。
"""
import os
import struct
import sys

from PIL import Image, ImageFilter, ImageFont

HEAVY = int(os.environ.get("HEAVY", "20"))   # 带 h 的：大粗（闲时 K、T 两行的大数字），4 倍图上每边长这么多像素（20 ≈ 每边粗 5 像素，用户 2026-12-01 挑的粗细）
BOLD = 2   # 带 b 的字号加粗多少（4 倍图上的像素；2 ≈ 笔画两边各粗 0.5 像素）


def charset():
    cps = set()
    cps.update(range(0x20, 0x7F))            # ASCII
    cps.update(range(0xA0, 0x100))           # 拉丁补充
    cps.update(range(0x2010, 0x2028))        # 破折号、引号、省略号
    cps.update(range(0x3000, 0x3040))        # 中文标点
    cps.update(range(0x3040, 0x3100))        # 日文平假名、片假名
    cps.update(range(0xFF01, 0xFF5F))        # 全角
    cps.update([0x00B7, 0x2027, 0x30FB, 0xFF5E])
    for hi in range(0xA1, 0xF8):             # GB2312 全部
        for lo in range(0xA1, 0xFF):
            try:
                cps.add(ord(bytes([hi, lo]).decode("gb2312")))
            except UnicodeDecodeError:
                pass
    for hi in range(0xA4, 0xC7):             # Big5 常用字
        for lo in list(range(0x40, 0x7F)) + list(range(0xA1, 0xFF)):
            if (hi, lo) > (0xC6, 0x7E):
                continue
            try:
                cps.add(ord(bytes([hi, lo]).decode("big5")))
            except UnicodeDecodeError:
                pass
    return sorted(cps)


def rle(px4):
    out = bytearray()
    i, n = 0, len(px4)
    while i < n:
        v = px4[i]
        j = i
        lim = 128 if v == 0 else 8
        while j < n and px4[j] == v and j - i < lim:
            j += 1
        cnt = j - i
        out.append(cnt - 1 if v == 0 else 0x80 | (v << 3) | (cnt - 1))
        i = j
    return bytes(out)


def build(src, size, cps, bold=0):
    font = ImageFont.truetype(src, size)
    font4 = ImageFont.truetype(src, size * 4) if bold else None
    ascent, descent = font.getmetrics()
    line_h = ascent + descent

    def render(ch):
        if not bold:
            mask, (ox, oy) = font.getmask2(ch, mode="L", anchor="ls")
            w, h = mask.size
            return ox, oy, w, h, bytes(mask)
        # 假粗体：放大 4 倍渲染，笔画四周各长 bold 个（4 倍图上的）像素，再缩回来，边缘干净。
        # bold=1 → 笔画两边各粗约 0.25 像素
        m4, (ox4, oy4) = font4.getmask2(ch, mode="L", anchor="ls")
        w4, h4 = m4.size
        if w4 == 0 or h4 == 0:
            return ox4 // 4, oy4 // 4, 0, 0, b""
        fx, fy = (ox4 - 4) // 4, (oy4 - 4) // 4
        W, H = -(-(ox4 + w4 + 4) // 4) - fx, -(-(oy4 + h4 + 4) // 4) - fy
        canvas = Image.new("L", (W * 4, H * 4), 0)
        canvas.paste(Image.frombytes("L", (w4, h4), bytes(m4)), (ox4 - fx * 4, oy4 - fy * 4))
        for _ in range(bold):
            canvas = canvas.filter(ImageFilter.MaxFilter(3))
        small = canvas.resize((W, H), Image.BOX)
        return fx, fy, W, H, small.tobytes()

    missing = render("")
    index, blobs, offset, skipped = [], [], 0, 0
    for cp in sorted(set(cps)):   # 必须按码位排序：板子上用二分查找
        ch = chr(cp)
        ox, oy, w, h, px = render(ch)
        adv = int(round(font.getlength(ch)))
        if cp != 0x20 and (ox, oy, w, h, px) == missing:
            skipped += 1
            continue
        if w > 255 or h > 255 or not (-128 <= ox < 128) or not (-128 <= oy < 128):
            skipped += 1
            continue
        px4 = [(v + 8) // 17 for v in px]   # 0–255 → 0–15，四舍五入
        blob = struct.pack("<bbBBBB", ox, oy, w, h, min(adv, 255), 0) + rle(px4)
        index.append((cp, offset))
        blobs.append(blob)
        offset += len(blob)
    header = b"YFNT" + struct.pack("<HHIBBBB", 2, 0, len(index), size, line_h, ascent, 0)
    base = len(header) + 8 * len(index)
    data = bytearray(header)
    for cp, off in index:
        data += struct.pack("<II", cp, base + off)
    for b in blobs:
        data += b
    print(f"字号 {size}px：行高 {line_h}，基线 {ascent}；收 {len(index)} 字，跳过 {skipped}；{len(data)/1024/1024:.2f} MB")
    return bytes(data)


def main():
    src, dst = sys.argv[1], sys.argv[2]
    # 字号后面带 d 的只做数字（角度画面的大数字）：0–9、负号、度
    specs = sys.argv[3:] or ["42", "34", "150d"]
    full = charset()
    digits = [ord(c) for c in "0123456789-\u2212\u00b0:."]
    latin = list(range(0x20, 0x7F)) + [0xB0, 0xB7]   # 带 a 的只做英文字母、数字、标点（小标注用）
    # 带 u 的：英文 + 程序里（src/ 下所有源文件的字符串）用到的中文，给设置页的小字用，不用收全套汉字
    import glob, os
    ui = set(latin)
    for fn in glob.glob(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src", "*.[ch]*")):
        ui.update(ord(c) for c in open(fn, encoding="utf-8").read() if ord(c) >= 0x80)
    ui = sorted(ui)
    # 带 b 的整套字加粗一点（假粗体）：放歌的歌名用
    # 带 h 的：大粗（数字）
    pick = lambda sp: digits if sp.endswith("d") else latin if sp.endswith("a") else ui if sp.endswith("u") else full
    fonts = [build(src, int(sp.rstrip("dabuh")), pick(sp.rstrip("bh")), HEAVY if sp.endswith("h") else BOLD if sp.endswith("b") else 0)
             for sp in specs]
    head = b"YFPK" + struct.pack("<I", len(fonts))
    pos = len(head) + 8 * len(fonts)
    entries, body = b"", b""
    for f in fonts:
        pad = (-pos) % 4
        body += b"\0" * pad
        pos += pad
        entries += struct.pack("<II", pos, len(f))
        body += f
        pos += len(f)
    with open(dst, "wb") as out:
        out.write(head + entries + body)
    print(f"字库包共 {pos/1024/1024:.2f} MB")


if __name__ == "__main__":
    main()
