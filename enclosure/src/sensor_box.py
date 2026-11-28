# 传感器盒：ESP32-C3 SuperMini + GY-521（MPU6050），杜邦线连接，贴在攀岩墙背板上。
# 固件按“传感器板面垂直于墙的转轴”算角度（bringup/sensor_sim/src/tilt.h：atan2(x, y)），
# 所以 GY-521 竖着插在右壁旁的槽里，板面 = 盒子的 YZ 面；盒盖箭头（X 方向）要和墙的转轴平行。
# 坐标：盒内 X 0..L、Y 0..W；盒底 z 0..2，盒内 z 2..TOP；盒盖在 TOP 以上。z 朝外（离开背板）。
# blender -b --factory-startup -P sensor_box.py -- <渲染临时目录>
import sys, os, math; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); sys.dont_write_bytecode = True
import bmesh, render
from render import *
OUT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '8-传感器盒'))

L, W = 39.0, 40.0            # 盒内长（沿转轴）、宽
WALL, FLOOR, LIDT = 2.0, 2.0, 2.0
TOP = 25.0                   # 盒体上沿 z（盒内高 23）
RO, RI = 3.0, 1.0            # 外、内圆角
# ---- C3 SuperMini 22.52×18，竖立，板面 XZ，元件朝 +Y，排针朝 -Y ----
C3_L, C3_W, C3_T = 22.52, 18.0, 1.0
YC = W-8.0                   # 板背面（排针那面）y
C3_X0 = 0.05                 # USB 那头的板边顶着左壁内面
C3_Z0 = FLOOR+1.0            # 板下沿
USB_Y, USB_Z = YC+C3_T+1.6, C3_Z0+C3_W/2     # USB-C 口中心
HOLE_W, HOLE_H = 13.0, 8.0   # 左壁插头孔：宽 13（沿 z）× 高 8（沿 y）
# C3 两头各一道窄竖槽，从上往下插：排针那面只靠两头 1 mm 宽的空边（排针座离板边约 1.1），元件那面只压进 0.4
# （两排排针中间不能放托板：往下插时下面那排针会被挡住）
C3_X1 = C3_X0+C3_L
SLOT_GAP, LIP_IN = 0.15, 0.4
POST_X1 = C3_X1+1.6                         # 远端竖柱
TAPE = 1.0                                  # GY-521 用的泡棉双面胶
# ---- GY-521 21.2×16.4，直针焊在背面（照片 2026-11-28）。竖立，板面 YZ，长边水平，排针那条长边朝上 ----
# 芯片那面朝右壁、什么都不碰；没芯片那面用双面胶贴在托板上，托板顶到排针座下面为止；针和杜邦头朝盒子中间（-X）伸
GY_L, GY_W = 21.2, 16.4
GY_X1 = L-3.0; GY_X0 = GY_X1-1.6            # 板子正面（芯片）在 +X，离右壁 3
GY_Y0, GY_Z0 = 2.0, FLOOR+1.0; GY_TOP = GY_Z0+GY_W
# ---- 盖子 ----
LIP_H, LIP_T, CLR = 1.6, 1.2, 0.15
SNAP_IN, SNAP = 0.3, 0.5     # 盖子唇边凸棱比盒壁内面多出 0.3（按下去盒壁要让开 0.3），盒壁卡槽深 0.5
# 上墙：盒底整面贴 VHB 泡棉双面胶，不用螺丝

def rrect(x0, x1, y0, y1, r):
    O = lambda cx, cy: (cx, cy)
    return [('L', (x0+r, y0), (x1-r, y0)), arc((x1-r, y0), (x1, y0+r), O(x1-r, y0+r), r), ('L', (x1, y0+r), (x1, y1-r)), arc((x1, y1-r), (x1-r, y1), O(x1-r, y1-r), r),
            ('L', (x1-r, y1), (x0+r, y1)), arc((x0+r, y1), (x0, y1-r), O(x0+r, y1-r), r), ('L', (x0, y1-r), (x0, y0+r)), arc((x0, y0+r), (x0+r, y0), O(x0+r, y0+r), r)]
def box(x0, x1, y0, y1, z0, z1): return prism(rect(x0, x1, y0, y1), z0, z1)
def base():
    b = prism(rrect(-WALL, L+WALL, -WALL, W+WALL, RO), 0, TOP)
    boo(b, prism(rrect(0, L, 0, W, RI), FLOOR, TOP+1))
    # C3 两头的窄竖槽：排针那面一条靠边、元件那面一条 0.4 的小唇、再加端头挡块
    z0, z1 = FLOOR-.1, TOP-.2; yb, yf = YC-SLOT_GAP/2, YC+C3_T+SLOT_GAP
    zu = TOP-LIP_H-.3                                                                    # 左壁旁的竖条低于盖子唇边
    boo(b, box(-.5, C3_X0+.95, YC-1.5, yb, z0, zu), 'UNION')                                # USB 那头：排针面靠边
    boo(b, box(-.5, C3_X0+LIP_IN, yf, yf+1.1, z0, USB_Z-HOLE_W/2-.3), 'UNION')              # USB 那头：元件面小唇，只在插线孔下面（上面会挡 USB 口往下插）
    p = box(C3_X1+.1, POST_X1, YC-3.0, yf+1.1, z0, z1)                                     # 远端挡块（顶住端边）
    boo(p, box(C3_X1-1.0, C3_X1+.2, YC-1.5, yb, z0+.05, z1-.05), 'UNION')                  # 远端：排针面靠边（排针座外 1 mm 空边）
    boo(p, box(C3_X1-LIP_IN, C3_X1+.2, yf, yf+1.1, z0+.05, z1-.05), 'UNION')               # 远端：元件面小唇
    boo(b, p, 'UNION')
    boo(b, box(12, 18, YC, YC+C3_T, FLOOR-.1, C3_Z0), 'UNION')                         # 托住板子下边（只在板厚范围）
    boo(b, box(-WALL-1, .5, USB_Y-HOLE_H/2, USB_Y+HOLE_H/2, USB_Z-HOLE_W/2, USB_Z+HOLE_W/2))   # USB 插头孔
    # GY-521 托架：托板 + 两头挡块 + 下边托条，都在没芯片那面或板边，芯片那面空着
    h = box(GY_X0-TAPE-2.0, GY_X0-TAPE, GY_Y0-1.5, GY_Y0+GY_L+1.5, FLOOR-.1, GY_TOP-3.5)
    for y0, y1 in ((GY_Y0-1.5, GY_Y0-.15), (GY_Y0+GY_L+.15, GY_Y0+GY_L+1.5)): boo(h, box(GY_X0-TAPE-1.9, GY_X1, y0, y1, FLOOR-.05, GY_TOP-3.55), 'UNION')
    boo(h, box(GY_X0-TAPE-.05, GY_X1, GY_Y0+.5, GY_Y0+GY_L-.5, FLOOR-.08, GY_Z0), 'UNION')
    boo(b, h, 'UNION')
    # 盖子卡槽（左右壁内侧）、撬盖小缺口（+Y 壁上沿）
    for x0, x1 in ((-SNAP, .3), (L-.3, L+SNAP)): boo(b, box(x0, x1, 6, W-6, TOP-1.2, TOP-.6))
    boo(b, box(L/2-4, L/2+4, W-.5, W+WALL+1, TOP-1.2, TOP+1))
    b.name = 'base'; return b
def lid():
    t = prism(rrect(-WALL, L+WALL, -WALL, W+WALL, RO), TOP, TOP+LIDT)
    lip = prism(rrect(CLR, L-CLR, CLR, W-CLR, max(RI-CLR, .3)), TOP-LIP_H, TOP+.5); boo(lip, prism(rrect(CLR+LIP_T, L-CLR-LIP_T, CLR+LIP_T, W-CLR-LIP_T, .3), TOP-LIP_H-1, TOP+1)); boo(t, lip, 'UNION')
    for x0, x1 in ((-SNAP_IN, CLR+.5), (L-CLR-.5, L+SNAP_IN)): boo(t, box(x0, x1, 8, W-8, TOP-1.1, TOP-.7), 'UNION')
    boo(t, box(8, 14, YC, YC+C3_T, C3_Z0+C3_W+.3, TOP+.5), 'UNION')        # 压住 C3 上沿，不让它从槽里跑出来
    boo(t, box(GY_X0, GY_X1, GY_Y0+8, GY_Y0+13, GY_TOP+.3, TOP+.5), 'UNION')   # 压住 GY-521 上沿
    a = [(-14, 0), (-9, 4), (-9, 1.3), (9, 1.3), (9, 4), (14, 0), (9, -4), (9, -1.3), (-9, -1.3), (-9, -4)]   # 双头箭头 = 转轴方向
    boo(t, prism(polyg([(L/2+x, W/2+y) for x, y in a[::-1]]), TOP+LIDT-.6, TOP+LIDT+1))   # 逆时针
    t.name = 'lid'; return t
# ---- 板子（查干涉、出图用）----
def c3(mats=None):
    P = []; X0, Z0 = C3_X0, C3_Z0
    P.append(('C3板', box(X0, X0+C3_L, YC, YC+C3_T, Z0, Z0+C3_W)))
    P.append(('USB座', box(X0, X0+7.5, YC+C3_T, YC+C3_T+3.2, USB_Z-4.47, USB_Z+4.47)))
    P.append(('C3元件', box(X0+.5, X0+C3_L-.5, YC+C3_T, YC+C3_T+2.5, Z0, Z0+C3_W)))   # 元件面除两头 0.5 的板边外整面按 2.5 高占满
    for zr in (Z0+1.38, Z0+C3_W-1.38):
        P.append(('C3排针座', box(X0+1.1, X0+C3_L-1.1, YC-2.5, YC, zr-1.27, zr+1.27)))
        P.append(('C3针', box(X0+1.1, X0+C3_L-1.1, YC-8.5, YC-2.5, zr-.4, zr+.4)))
    for k, zr in ((2, Z0+1.38), (3, Z0+1.38), (4, Z0+1.38), (1, Z0+C3_W-1.38)):   # GND 3V3 GPIO4 / GPIO5
        x = X0+2.37+2.54*(k-1); P.append(('C3杜邦头', box(x-1.27, x+1.27, YC-16.5, YC-2.5, zr-1.27, zr+1.27)))
    return P
def gy521(n=8):   # 直针焊在背面，排针那条长边朝上；n：画几个杜邦头（查干涉用 8，出图用 4）
    zc = GY_TOP-1.5; ya, yb = GY_Y0+.45, GY_Y0+GY_L-.45
    P = [('GY板', box(GY_X0, GY_X1, GY_Y0, GY_Y0+GY_L, GY_Z0, GY_TOP)), ('GY元件', box(GY_X1, GY_X1+2.5, GY_Y0, GY_Y0+GY_L, GY_Z0, GY_TOP)),   # 芯片面整面占满
         ('GY排针座', box(GY_X0-2.5, GY_X0, ya, yb, zc-1.27, zc+1.27)),
         ('GY针', box(GY_X0-8.5, GY_X0-2.5, ya, yb, zc-.4, zc+.4))]
    for k in range(n):   # 用哪 4 根看板子朝哪头放，查干涉时 8 个位置都查
        y = ya+1.27+2.54*k; P.append(('GY杜邦头', box(GY_X0-16.5, GY_X0-2.5, y-1.27, y+1.27, zc-1.27, zc+1.27)))
    return P
def plug(): return box(-WALL-25, C3_X0, USB_Y-3.25, USB_Y+3.25, USB_Z-6.25, USB_Z+6.25)
def manifold(o):
    bm = bmesh.new(); bm.from_mesh(o.data); bad = sum(not x.is_manifold for x in bm.edges); bm.free(); return bad
def ov(A, B):
    def cp(o): n = o.copy(); n.data = o.data.copy(); bpy.context.collection.objects.link(n); bpy.context.view_layer.update(); return n
    a, b = cp(A), cp(B); boo(a, b, 'INTERSECT'); v = abs(vol(a)) if len(a.data.polygons) else 0; bpy.data.objects.remove(a); return v

if __name__ == '__main__':
    os.makedirs(OUT, exist_ok=True)
    for name, fn in (('盒体_box', base), ('盒盖_lid', lid)):
        clear(); o = fn(); d = o.dimensions
        print('PART', name, 'vol', round(vol(o), 1), 'size', [round(x, 2) for x in d], 'nonmanifold', manifold(o)); stl(o, f'{OUT}/{name}.stl')
    clear(); b = base(); l = lid(); rep = []
    for n, o in c3()+gy521()+[('插头', plug())]:
        for k, q in (('盒体', b), ('盒盖', l)):
            v = ov(o, q)
            if v > .01: rep.append((n, k, round(v, 3)))
    v = ov(b, l); rep += [('盒体', '盒盖', round(v, 3))] if v > .01 else []
    for nm, fn in (('C3', c3), ('GY', gy521)):   # 往下插的过程：板子在上方 dz 处，不能碰到盒体
        for dz in (1, 3, 6, 10, 15, 20, 25):
            for n, o in fn():
                o.location.z += dz; bpy.context.view_layer.update(); v = ov(o, b)
                if v > .01: rep.append(('插入', nm, n, dz, round(v, 3)))
    print('OVERLAPS', rep)
    print('outer', L+2*WALL, W+2*WALL, TOP+LIDT, 'usb_center_y/z', round(USB_Y, 2), round(USB_Z, 2), 'gy_top', GY_TOP, 'lip_bottom', TOP-LIP_H)
    RD = sys.argv[sys.argv.index('--')+1] if '--' in sys.argv else None
    if RD:
        BX = lambda: mat('bx', (.55, .55, .57), .5)
        def boards(dz=0.):
            M = dict(c3=mat('c3', (.15, .15, .17), .5), gy=mat('gy', (.1, .25, .6), .5), dp=mat('dp', (.8, .15, .1), .6), hd=mat('hd', (.02, .02, .02), .6),
                     pin=mat('pin', (.8, .7, .45), .3, 1), part=mat('pt', (.05, .05, .05), .5))
            for n, o in c3()+gy521(4):
                k = 'dp' if '杜邦' in n else 'hd' if '排针座' in n else 'pin' if ('针' in n or '焊点' in n or 'USB' in n) else 'part' if '元件' in n else 'gy' if n.startswith('GY') else 'c3'
                setm(o, M[k]); o.location.z += dz
        # 开盖俯视：看板子怎么放（盖子翻过来放在右边）
        clear(); scene(1500, 900); setm(base(), BX()); boards()
        t = setm(lid(), BX()); t.rotation_euler = (math.pi, 0, 0); t.location = (L+2*WALL+14, W, TOP+LIDT+TOP); bpy.context.view_layer.update()
        cam((-.12, -.22, 1), (L+12, W/2, 10), 112); go('open.png')
        # 空盒俯视：看托板和挡块
        clear(); scene(900, 900); setm(base(), BX()); cam((-.12, -.22, 1), (L/2, W/2, 10), 58); go('empty.png')
        # 盖好、插着线
        clear(); scene(1100, 900); setm(base(), BX()); setm(lid(), BX()); setm(plug(), mat('pl', (.2, .2, .22), .45))
        cam((-.45, -.6, .75), (L/2-12, W/2, 12), 100); go('closed.png')
