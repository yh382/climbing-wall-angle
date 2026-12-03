# V7 剖面示意（尺寸取自 src/v7.py，过上方卡扣那一刀）。横向 z：左边正面、右边墙；纵向 r：离圆心的距离。
from PIL import Image, ImageDraw, ImageFont
K = 30; Z0, R0 = -9.0, 30.0; W, H = 2150, 1120; OX, OY = 640, 70
F = ImageFont.truetype('/System/Library/Fonts/Hiragino Sans GB.ttc', 30); FS = ImageFont.truetype('/System/Library/Fonts/Hiragino Sans GB.ttc', 24)
im = Image.new('RGB', (W, H), 'white'); d = ImageDraw.Draw(im)
def P(z, r): return (OX+(z-Z0)*K, OY+(58.5-r)*K)
def poly(pts, fill, outline=None): d.polygon([P(z, r) for z, r in pts], fill=fill, outline=outline)
def box(z0, z1, r0, r1, fill): poly([(z0, r0), (z1, r0), (z1, r1), (z0, r1)], fill)
BEZ, BODY, BASE = '#d9d3c8', '#45454a', '#2c2c30'
# 墙
box(18, 22, R0, 58.5, '#e6e6e6')
# 底座
box(15, 18, R0, 55, BASE)
# 前圈：压边（45° 斜口）+ 裙边（槽 z 9.8–13.4、r 53.6–54.7，槽顶 45° 斜面；这一刀在凸块正中，正好是收紧坡的一半，槽顶已压低 0.3）+ 内唇（r 48.2–49.1、z 3.0–4.3，后口 45° 导入斜角，套玻璃单边 0.3 定位）
poly([(0, 41.52), (0, 55), (1, 56), (14.8, 56), (14.8, 53.6), (13.1, 53.6), (12.0, 54.7), (9.8, 54.7), (9.8, 53.6), (3.0, 53.6), (3.0, 49.1), (4.3, 49.1), (4.3, 48.7), (3.9, 48.2), (3.0, 48.2), (3.0, 39.32), (2.2, 39.32)], BEZ)
# 后座：正面做平 z=4.4（粘屏面=贴床面，朝下打印无悬空无支撑，外棱倒角 0.4），菱形凸块（前后 45°）
poly([(4.4, 39.0), (4.4, 52.9), (4.8, 53.3), (10, 53.3), (11, 54.3), (12.3, 54.3), (13.3, 53.3), (15, 53.3), (15, 49.0), (7.0, 49.0), (7.0, 39.0)], BODY)
# 屏
box(3.4, 4.1, R0, 47.93, '#101418')          # 玻璃
box(4.1, 4.4, 39.0, 47.9, '#f08a1c')          # 屏自带背胶
box(4.1, 7.06, R0, 36.5, '#9a9a9e')           # 液晶模组
box(7.51, 9.11, R0, 35.5, '#2f5f9e')          # 电路板
# 手指
d.ellipse([P(-7.2, 38.0)[0], P(-7.2, 38.0)[1], P(-1.2, 32.0)[0], P(-1.2, 32.0)[1]], fill='#f1cdb3', outline='#c99b7c', width=3)
def arrow(a, b, col='#d0421b', w=5):
    d.line([a, b], fill=col, width=w); import math
    ang = math.atan2(b[1]-a[1], b[0]-a[0])
    for s in (2.6, -2.6): d.line([b, (b[0]-22*math.cos(ang+s/6), b[1]-22*math.sin(ang+s/6))], fill=col, width=w)
arrow(P(-1.0, 35.0), P(3.3, 35.0))
def lab(txt, at, pos, f=F, col='#222222'):
    left = pos[0] < OX; bb = d.textbbox((0, 0), txt, font=f); w, h = bb[2]-bb[0], bb[3]-bb[1]
    d.line([P(*at), pos], fill='#999999', width=2)
    d.text((pos[0]-w-10 if left else pos[0]+10, pos[1]-h/2-7), txt, font=f, fill=col)
XL, XR = OX-30, P(22, 0)[0]+30
lab('前圈：挡黑边，正面 45° 斜口', (1.2, 50.0), (XL, 150))
lab('压边离玻璃 0.4，不压玻璃', (3.2, 41.0), (XL, 330), FS, '#666666')
lab('前圈内唇：套玻璃定位（单边 0.3、带斜角）', (3.7, 48.6), (XL, 480), FS, '#666666')
lab('按屏的力：玻璃 → 背胶 → 后座 → 底座 → 墙', (-1.0, 35.0), (XL, 700), FS, '#d0421b')
lab('玻璃', (3.75, 31.0), (XL, 960))
lab('卡扣：45° 斜面，拧到头槽顶收紧', (11.6, 54.2), (XR, 110))
lab('后座（正面做平，屏粘在上面）', (9.0, 51.0), (XR, 230))
lab('屏自带的环形背胶', (4.25, 46.0), (XR, 360), F, '#c5650c')
lab('墙上的底座（磁铁吸住）', (16.5, 45.0), (XR, 520))
lab('墙', (20.0, 40.0), (XR, 650))
lab('电路板', (8.3, 33.0), (XR, 800))
lab('液晶模组', (5.6, 31.0), (XR, 930))
d.text((40, H-55), '剖面示意：过上方卡扣切一刀，按真实尺寸画。左边是正面，右边是墙。', font=FS, fill='#666666')
im.save('/Users/bethepond/yanu_hardware/enclosure/6-V7-打印两件式/剖面.png')
