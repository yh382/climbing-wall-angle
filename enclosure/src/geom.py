# 木框和背板的唯一尺寸来源。单位 mm。坐标：从背面看，x 向右，y 向上，z=0 是正面，z 越大越靠墙。
# 屏从背面放进去：屏先用 4 个 M2 铜柱拧在背板上，背板再旋转卡到木框上，不用胶。
import math
R_OUT, T = 56.0, 15.0            # 外径 112，厚 15
CH = 1.0                          # 正面外圈倒角
R_OPEN = 41.3                     # 正面开口 Ø82.6（可视区 70.64，每边露 6 mm 黑边给手指）
BEV, BEV_W = 2.2, 3.8             # 斜口：深 2.2、宽 3.8，与正面夹 30°，外沿 Ø90.2
LIP = 3.0                         # 压边厚（口部直边 0.8）
R_GL, Z_GL = 48.3, 5.0            # 玻璃槽 Ø96.6（玻璃 95.86），到 z=5
R_CAV = 49.0                      # 背腔 Ø98，一直到背面
SLOT_W, SLOT_Z = 3.0, 8.0         # 出线槽：半宽、槽底 z（深 7）
GLASS_Z = 3.3                     # 玻璃正面：离压边 0.3，不受压
STANDOFF, SPACER = 9.7, 2.0       # 玻璃正面到铜柱顶、尼龙垫柱
PCD_R, HOLE_DEPTH, RH = 52.0, 9.0, 1.2
HOLE_ANG = [45, 135, 248, 292]   # 避开两个 USB 口的加深区
R_REL, REL = 50.5, (13.0, 64.5)   # USB 口旁木壁加深到 Ø101：水平线往下 13°–64.5°，左右各一段
P_R, P_T = 55.0, 3.0              # 背板 Ø110 x 3
TURN, BAY_E, BAY_S = 12.0, 3.8, 1.6   # 旋转角、进口半宽、槽半宽（卡口朝外敞开）
KEY_X, KEY_Y, KEY_UP, KEY_R, KEY_S = 30.0, 27.5, 5.5, 4.5, 2.25
BOOT = (-41.5, 8.6, 6.5)
CABLE = (38.5, 0.0, 10.0)         # 过线孔 Ø20
M2 = [(29.5, 15.14), (-29.5, 15.14), (18.0, -25.56), (-18.0, -25.56)]; M2_R = 1.2
assert GLASS_Z+STANDOFF+SPACER == T

def pol(r, a): return (r*math.cos(math.radians(a)), r*math.sin(math.radians(a)))

# 2D 段：('L',p,q) 或 ('A',p,q,圆心,半径,逆时针?)
def arc(p, q, c, r, ccw=True): return ('A', p, q, c, r, ccw)
def circle(c, r):
    a, b = (c[0]+r, c[1]), (c[0]-r, c[1])
    return [arc(a, b, c, r), arc(b, a, c, r)]
def rev(loop):
    out = []
    for s in reversed(loop):
        out.append(('L', s[2], s[1]) if s[0] == 'L' else ('A', s[2], s[1], s[3], s[4], not s[5]))
    return out
def ring_parts(R):
    """圆周在出线槽处断开：[右缘→0°, 0→180°, 180°→左缘], 槽口那段"""
    O = (0, 0); ys = -math.sqrt(R**2-SLOT_W**2); sr, sl = (SLOT_W, ys), (-SLOT_W, ys); e, w = (R, 0.0), (-R, 0.0)
    return [arc(sr, e, O, R), arc(e, w, O, R), arc(w, sl, O, R)], arc(sl, sr, O, R)
def cavity_parts():               # 背腔轮廓：Ø98，两段加深到 Ø101；从出线槽右缘逆时针到左缘
    O = (0, 0); R, Q = R_CAV, R_REL; base, cn = ring_parts(R); sr, sl = cn[2], cn[1]; P = pol; a, b = REL
    A = lambda r, x, y: arc(P(r, x), P(r, y), O, r)
    return [arc(sr, P(R, -b), O, R), ('L', P(R, -b), P(Q, -b)), A(Q, -b, -a), ('L', P(Q, -a), P(R, -a)), arc(P(R, -a), (R, 0.), O, R), arc((R, 0.), (-R, 0.), O, R), arc((-R, 0.), P(R, 180+a), O, R),
            ('L', P(R, 180+a), P(Q, 180+a)), A(Q, 180+a, 180+b), ('L', P(Q, 180+b), P(R, 180+b)), arc(P(R, 180+b), sl, O, R)], cn
def holes(): return [circle(pol(PCD_R, a), RH) for a in HOLE_ANG]
def keyhole(x):                   # 逆时针
    yk = KEY_Y+math.sqrt(KEY_R**2-KEY_S**2); top = KEY_Y+KEY_UP
    a, b, c, d = (x+KEY_S, yk), (x+KEY_S, top), (x-KEY_S, top), (x-KEY_S, yk)
    bot = (x, KEY_Y-KEY_R)
    return [('L', a, b), arc(b, c, (x, top), KEY_S), ('L', c, d), arc(d, bot, (x, KEY_Y), KEY_R), arc(bot, a, (x, KEY_Y), KEY_R)]
def bite(a):                      # 背板边缘的一个卡口（沿外圆逆时针走）：进口在 a-TURN，锁住在 a
    O = (0, 0); R = PCD_R; E, L = pol(R, a-TURN), pol(R, a); Ri = R-BAY_S
    ue, te, ul, tl = pol(1, a-TURN), pol(1, a-TURN+90), pol(1, a), pol(1, a+90); P = lambda c, u, t, x, y: (c[0]+u[0]*x+t[0]*y, c[1]+u[1]*x+t[1]*y)
    s = P(E, ue, te, math.sqrt(P_R**2-BAY_E**2)-R, -BAY_E); e0, e1 = P(E, ue, te, 0, -BAY_E), P(E, ue, te, -BAY_E, 0)
    d = math.degrees(math.acos((Ri*Ri+R*R-BAY_E**2)/(2*Ri*R))); pi = pol(Ri, a-TURN+d); pe = pol(Ri, a)
    l1 = P(L, ul, tl, 0, BAY_S); f = P(L, ul, tl, math.sqrt(P_R**2-BAY_S**2)-R, BAY_S)
    return s, [('L', s, e0), arc(e0, e1, E, BAY_E, False), arc(e1, pi, E, BAY_E, False), arc(pi, pe, O, Ri), arc(pe, l1, L, BAY_S, False), ('L', l1, f)], f
def plate_outer():                # 背板外轮廓，逆时针
    B = [bite(a) for a in HOLE_ANG]; out = []
    for (s, l, f), n in zip(B, B[1:]+B[:1]): out += l+[arc(f, n[0], (0, 0), P_R)]
    return out
def plate_cuts():                 # 背板内部通孔
    return [keyhole(KEY_X), keyhole(-KEY_X), circle(BOOT[:2], BOOT[2]), circle(CABLE[:2], CABLE[2])]+[circle(c, M2_R) for c in M2]
def area(loop):
    s = 0
    for g in loop:
        if g[0] == 'L': s += (g[1][0]*g[2][1]-g[2][0]*g[1][1])/2
        else:
            (x0, y0), (x1, y1), (cx, cy), r, ccw = g[1], g[2], g[3], g[4], g[5]
            a0 = math.atan2(y0-cy, x0-cx); a1 = math.atan2(y1-cy, x1-cx)
            d = (a1-a0) % (2*math.pi) if ccw else -((a0-a1) % (2*math.pi))
            s += (r*r*d + cx*(y1-y0) - cy*(x1-x0))/2
    return s
