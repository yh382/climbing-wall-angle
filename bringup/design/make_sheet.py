#!/usr/bin/env python3
"""把 gallery 输出的 *.rgb 拼成三张带编号和说明的大图。用法：python3 -P make_sheet.py <输出目录> <字体.otf>"""
import sys
from PIL import Image, ImageDraw, ImageFont

out, fontp = sys.argv[1], sys.argv[2]
SHEETS = {
    "角度画面": [
        ("A", "现在的版本", "字母、大数字，下面一张小示意图：竖线是基准，白线是墙，木色小点停下后往上爬。"),
        ("B", "量角器", "整块屏是一个表盘，刻度 −30° 到 90°，指针就是墙。最像“仪表”。"),
        ("C", "一根线", "一条白线贯穿全屏就是墙，虚线是竖直，数字放在空的那一边。最简洁、最有张力。"),
        ("D", "只看数字", "大数字居中，外圈一段刻度弧，木色弧和小点指到当前角度。和音乐的进度环是一个语言。"),
        ("E", "墙的样子", "画一面木色墙板和岩点，小点像人在爬。最直观、最可爱。"),
        ("F", "K、T 同屏", "两块板一起动时上下两行，各自字母、数字、小示意图。"),
        ("G", "叠在封面上", "放歌时调角度，不黑屏换页，直接在更暗的模糊封面上叠 D 的样子。"),
    ],
    "音乐画面": [
        ("M1", "现在的版本", "模糊流动的封面当背景，歌名歌手居中，封面主色的进度环。"),
        ("M2", "清晰小封面", "背景还是模糊封面，中间放一张清晰的圆角封面，字在下面。最像手机锁屏。"),
        ("M3", "夜间纯黑", "不用封面背景，只有字和彩色进度环。最克制，适合晚上或者想安静的时候。"),
        ("M4", "加歌词", "网易云会把正在唱的那一句发过来，可以在歌名下面显示（只对网易云有效）。"),
    ],
    "其他可以显示的": [
        ("O1", "时钟", "没在放歌、也没在调墙的时候，淡淡地显示时间。连着 Wi‑Fi 自动对时。"),
        ("O2", "指力板计时", "点一下开始，“挂 7 秒、休息 3 秒”这类间歇计时，木色环倒数。离墙近的人用得上。"),
        ("O3", "今天的墙", "这面墙今天调了几次、哪个角度最常用。数据来自角度传感器，岩馆独有。"),
        ("O4", "活动通知", "定线之夜、比赛、闭馆时间。在设置页里用手机写几行字就行。"),
        ("O5", "扫码连 Wi‑Fi", "点一下屏幕显示二维码，客人扫码连 Wi‑Fi 或关注公众号。（图里是示意，不是真码）"),
        ("O6", "天气和手感", "当地温度、湿度，再给一句“今天手感不错”之类的提示。要连网查天气。"),
    ],
    "Tensio调性": [
        ("T1", "开机 / 待机", "黑底上印 logo，下面细体大写 TENSIO LAB，字距拉开，和门口铭牌一样。logo 带印章颗粒。"),
        ("T2", "角度 · 仪器", "黑底、细刻度、等宽数字（38 变 39 不左右跳）。上面一根短横线，学铭牌上浮着的那根石条。弧和点用灯箱的暖橙色。"),
        ("T3", "角度 · logo 长条就是墙", "logo 的一根长条转到墙的角度，带印章颗粒。墙调到 34° 左右时，正好和 logo 里的倾斜一样。"),
        ("T4", "角度 · 纸印", "logo 那种米色纸底、油墨黑字，数字也带印章颗粒；外圈一小段长条当指针。亮底，白天最像 logo。"),
        ("T5", "角度 · 洞石刻字", "照门口的洞石铭牌：米灰石纹、字是刻进去的。最贴门头，但亮底在暗处会比较显眼。"),
        ("T6", "音乐 · 现在的版本加馆的细节", "保持模糊封面，进度环往里收、加粗；底下一个很淡的小 logo。"),
        ("T7", "音乐 · 展签", "纸底、清晰封面、歌名歌手，像美术馆墙上的作品标签；进度是一根细线。"),
        ("T8", "闲时 · 树影", "照片里白墙上的树影，慢慢摇；中间淡淡的时间。板子上可以用现在的背景扭动代码让影子晃。"),
    ],
    "Tensio两行（K、T一起动）": [
        ("T2k", "仪器 · 两行", "外圈橙色是 K，刻度里面那圈暖白是 T；左边字母的颜色和各自的指针一致。"),
        ("T3k", "logo 长条 · 两行", "两根长条并排立着，各转到自己的角度，看起来像半个标志；数字在上面左右排。"),
        ("T4k", "纸印 · 两行", "外圈两段小长条当指针，橙色是 K、黑色是 T。"),
        ("T5k", "洞石 · 两行", "浮着的石条把两行隔开；外圈橙点是 K，里面刻出来的点是 T。"),
    ],
    "设置页": [
        ("S1", "主菜单 · 滚动列表", "像手表那样上下滑，中间那行是选中的，下面一行橙字写当前状态，点一下进入。长按 3 秒进设置，30 秒没人碰自动退出。"),
        ("S2", "主菜单 · 一圈图标", "六个设置围成一圈，中间是 logo。一眼能看全，点哪个进哪个。"),
        ("S3", "亮度", "沿着圆边拖橙色弧调亮度；放歌、调角度、闲时三个画面各一档，点下面的字切换。"),
        ("S4", "Wi‑Fi 列表", "附近的网络，信号格在名字右边。选中一个就弹出扫码页。"),
        ("S5", "Wi‑Fi 扫码", "屏上的码让手机连到这块屏，在手机上输密码（屏上打字太小）。输完屏自己连上。图里是示意，不是真码。"),
        ("S6", "手机", "已配对的手机和状态；橙色按钮开 3 分钟配对；长按一部可以忘记。"),
        ("S7", "配对中", "3 分钟倒数环，屏上写好步骤。以后如果能让 iPhone 设置里直接看到这块屏，就省掉 LightBlue 那一步。"),
        ("S8", "角度归零", "装墙时用：墙放竖直，点“设为 0°”，抵掉传感器装歪的那一点。"),
        ("S9", "闲时时钟", "开关和显示时段，加减按钮改时间。"),
        ("S10", "角度风格", "四种风格的小图，点一下选进或移出轮换（橙圈 + 对勾 = 在轮换里）；“试一下”演示一次调角度。"),
        ("S11", "忘记手机", "在手机页点一部，确认后删掉它的配对。"),
        ("S12", "Wi‑Fi（这一版）", "先只看连的是哪个、信号和地址；扫码换 Wi‑Fi 下一版做。"),
    ],
}

f_code = ImageFont.truetype(fontp, 40)
f_name = ImageFont.truetype(fontp, 30)
f_desc = ImageFont.truetype(fontp, 22)
f_title = ImageFont.truetype(fontp, 44)

def tile(code):
    raw = open(f"{out}/{code}.rgb", "rb").read()
    im = Image.frombytes("RGB", (480, 480), raw)
    mask = Image.new("L", (480 * 2, 480 * 2), 0)
    ImageDraw.Draw(mask).ellipse([0, 0, 480 * 2 - 1, 480 * 2 - 1], fill=255)
    mask = mask.resize((480, 480), Image.LANCZOS)
    base = Image.new("RGB", (520, 520), (30, 28, 26))
    d = ImageDraw.Draw(base)
    d.ellipse([4, 4, 515, 515], fill=(12, 12, 12))      # 外框
    base.paste(im, (20, 20), mask)
    return base

def wrap(d, text, font, width):
    lines, cur = [], ""
    for ch in text:
        if d.textlength(cur + ch, font=font) > width:
            lines.append(cur); cur = ch
        else:
            cur += ch
    if cur: lines.append(cur)
    return lines

only = sys.argv[3] if len(sys.argv) > 3 else None
PALETTE = [("纸", (241, 236, 219)), ("油墨", (26, 24, 22)), ("灯箱橙", (238, 162, 90)), ("洞石", (222, 210, 190)), ("铝", (150, 155, 160))]
for name, items in SHEETS.items():
    if only and name != only: continue
    cols = 4 if len(items) > 4 else len(items)
    if len(items) == 6: cols = 3
    rows = (len(items) + cols - 1) // cols
    W, H = 560, 760
    sheet = Image.new("RGB", (cols * W + 40, rows * H + 120), (30, 28, 26))
    d = ImageDraw.Draw(sheet)
    d.text((40, 36), name, font=f_title, fill=(236, 232, 224))
    if name == "Tensio调性":   # 右上角放从照片和 logo 里取的颜色
        x = sheet.width - 40
        for lab, col in reversed(PALETTE):
            w = d.textlength(lab, font=f_desc) + 70
            x -= w
            d.rounded_rectangle([x, 40, x + 44, 84], 8, fill=col, outline=(90, 88, 84))
            d.text((x + 54, 50), lab, font=f_desc, fill=(170, 166, 158))
    for i, (code, title, desc) in enumerate(items):
        x, y = 40 + (i % cols) * W, 120 + (i // cols) * H
        sheet.paste(tile(code), (x, y))
        d.text((x + 4, y + 536), code, font=f_code, fill=(250, 199, 117))
        d.text((x + 4 + d.textlength(code, font=f_code) + 14, y + 544), title, font=f_name, fill=(236, 232, 224))
        for k, line in enumerate(wrap(d, desc, f_desc, 500)):
            d.text((x + 4, y + 596 + k * 32), line, font=f_desc, fill=(170, 166, 158))
    sheet.save(f"{out}/{name}.png")
    print(f"{out}/{name}.png")
