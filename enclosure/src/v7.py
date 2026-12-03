# V7（打印版，两件式）：屏用自带环形背胶粘在“后座”上；“前圈”盖住黑边，旋转卡扣锁到后座上；后座靠 4 对磁铁吸在墙上的底座。
# 全程不用螺丝和胶水（磁铁除外），墙不打孔。坐标同 geom.py：从背面看 x 右 y 上，z=0 是正面。
# blender -b --factory-startup -P v7.py -- <渲染临时目录>      （不带目录只出 STL + 检查）
import sys, os, math, json; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); sys.dont_write_bytecode = True
import bmesh, render
from render import *
OUT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '6-V7-打印两件式'))

# ---- 前圈（看得见的那块）----
R_O = 56.0; CHF = 1.0               # 外径 112，正面外倒角 1
R_OP = 70.64/2+4.0                  # 开口 Ø78.64：露黑边 4 mm
BEVD, BEVW = 2.2, 2.2               # 斜口 45°
LIPT = 3.0                          # 压边厚（斜口 2.2 + 直边 0.8），和用户选的 45° 那版一样
SK_IN, SK_END = 53.6, 14.8          # 裙边内半径（离后座 0.3），裙边到 z=14.8（比后座背面短 0.2，靠后座贴底座）
BZLIP = 48.2                        # 前圈内唇内半径：套住凸出的玻璃（玻璃 47.93，单边 0.3，后口加 45° 导入斜角让玻璃自动落中），定位+挡黑边（2026-11-29：后座正面做平后，定位改由前圈内唇承担）
# ---- 玻璃和背胶 ----
GAP = 0.4                           # 玻璃正面离压边 0.4：背胶厚 0–0.7 都不会被压边顶到
TAPE = 0.3                          # 屏自带背胶厚度（未量）
GZ = LIPT+GAP                       # 玻璃正面 z
SEAT = GZ+.7+TAPE                   # 后座托玻璃的那一面
# ---- 后座 ----
B_R, B_T = 53.3, 15.0               # 后座外半径（裙边里留 0.2）、背面 z
RIM_IN = 48.3                       # 前沿围住玻璃：Ø96.6（玻璃 95.86）
HOLE_R = 39.0                       # 让屏模组穿过去：模组 Ø73，单边留 2.5（原 1.0）。屏背后的模组和玻璃本身就不同心，这里只管粘得住，不靠它定位
NOTCH_X, NOTCH_R = 23.0, 49.0       # 底部给排线/下舌的缺口：下舌 ±20.4，单边留 2.6（原 1.6），同样是让模组偏心
CAV_Z = 7.0                         # 背腔 Ø98（USB 口旁 Ø101）从这里开始；插头最前 7.46
SLW, SLZ = 4.0, 7.5                 # 出线槽半宽、槽底（宽 8、深 7.5，粗一点的线也能压进去）
# ---- 充电口（UART，背面看右下 -45°）----
OPEN_A0, OPEN_A1, OPEN_Z = -103.0, -30.0, 6.0  # 后座右下角一个大敞口（257°→330°，z 6 起）：插头直插拔、线也从这出，不再单设窄出线槽；左下磁铁在 238°，离左缘很远；前圈裙边盖住，外面看不到
BREC_W, BREC_D = 12.0, 1.5          # 底座正面在插头后面挖浅坑：±12°、深 1.5（厚插头不顶底座）
# ---- 卡扣 ----
LUG_A, LUG_W = [90, 210, 340], 5.0  # 后座外侧 3 个凸块：中心角、半角宽（右下那个从 330 挪到 340，给充电口让位）
LUG_Z0, LUG_Z1, LUG_OUT = 10.0, 13.3, 54.3  # 凸块截面是菱形：根部 z 10–13.3，尖部 z 11–12.3，前后都是 45° 斜面（正面朝下打印没有悬空）
TURN7 = 20.0                        # 从正面看顺时针拧 20° 锁住（背面看角度增加）
GR_Z0, GR_Z1, GR_OUT = 9.8, 13.4, 54.7      # 前圈里的槽：槽顶（朝墙那面，挂住凸块的受力面）做成 45° 斜面，和凸块后斜面平行、轴向留 0.4；槽底离凸块尖 0.4
BUMP_DA, BUMP_H, BUMP_R = 5.8, 0.6, 1.0     # 防松凸筋：槽底上一条竖的圆弧筋，往里凸 0.6（比凸块尖多压 0.2，靠裙边弹一下越过去），在锁死位凸块边上 0.15°（约 0.15 mm）处
PRE, PRE_A0, PRE_A1 = 0.6, -2.0, 2.0        # 拧到头收紧：槽顶在锁死端压低 PRE（凸块中心角 +PRE_A0 以内全压低，到 +PRE_A1 线性过渡到 0，是一段约 9° 的坡）。
                                            # 前后松动量 0.5（内唇圈到后座 0.1 + 凸块到槽顶 0.4），PRE=0.6 即贴住后还有 0.1 过盈，靠 45° 斜面把裙边撑开一点吃掉。太紧就减小 PRE，还松就加大
ANG_CLR = 0.8                       # 进口和横槽比凸块每边宽 0.8°（约 0.75 mm）
# ---- 磁铁、底座 ----
MAG_D, MAG_H, MAG_RR = 5.0, 2.0, 48.5
MAG_A = [45, 135, 238, 355]; PAD_Z = 7.0   # 磁铁柱从背腔底 CAV_Z=7 起实心长上来（免支撑），每颗 Ø9 圆台、壁厚 1.9 整圈兜住。
                                    # 左下那颗 250 → 238（2026-11-29）：250 时座落在排线缺口上、孔壁缺 157°；238 在下舌和左 USB 插头之间，整圈都是实的。355 那颗由 290 挪来避开充电线
HOLE7, MOUTH_R, MOUTH_D = 3.4, 2.9, 1.0     # 后座磁铁孔深 3.4 = 磁铁 2 + 底座磁铁凸出 1 + 0.4；孔口 1 mm 放大到 Ø5.8，让底座凸出的磁铁好插（FDM 小孔会缩）
FE_CH = 0.4                         # 后座贴床那一圈外棱倒角：象脚不会胀进前圈裙边（间隙只有 0.3）
PL_R, PL_T, PL_POCKET = 55.0, 3.0, 1.0
# ---- 木框版：木圈代替前圈。木头里铣不了卡扣横槽，改成 6 对 Ø3×2 小磁铁，吸在后座前沿上 ----
R_OW = 57.0                         # 木圈外径 114（比打印前圈大 2，裙边才有 3.3 厚，木头不易裂）
R_BW = 53.7                         # 木圈内孔 Ø107.4，离后座 0.4（木头会随湿度胀缩）
FM_D, FM_H, FM_R = 3.0, 2.0, 50.8   # 木圈磁铁 Ø3×2，在 Ø101.6 圆上（后座前沿 48.3–53.3 正中）
FM_A = [350, 40, 90, 140, 190, 240] # 背面看的角度；右下充电口那段空着，不对称所以只有一个方向装得上
FM_HOLE = 1.6                       # 孔 Ø3.2
FM_WD, FM_BD = 1.2, 2.9             # 木圈孔深 1.2（磁铁露出 0.8 当定位销），后座孔深 2.9

def sector(a, w, ri, ro):
    O = (0, 0); a0, a1 = a-w, a+w
    return [('L', pol(ri, a0), pol(ro, a0)), arc(pol(ro, a0), pol(ro, a1), O, ro), ('L', pol(ro, a1), pol(ri, a1)), arc(pol(ri, a1), pol(ri, a0), O, ri, False)]
def slot_poly(w): return rect(-w, w, -70, -40)
def tighten(g, a, pre):   # 把横槽刀具的槽顶（45° 斜面）在锁死端压低 pre：只挪槽顶上的顶点，槽顶仍是不悬空的斜面
    bm = bmesh.new(); bm.from_mesh(g.data); bmesh.ops.triangulate(bm, faces=bm.faces); zc = GR_Z1-(GR_OUT-SK_IN)-1e-4
    for v in bm.verts:
        if v.co.z > zc:
            d = (math.degrees(math.atan2(v.co.y, v.co.x))-a+180) % 360-180
            v.co.z -= pre*min(1., max(0., (PRE_A1-d)/(PRE_A1-PRE_A0)))
    bm.to_mesh(g.data); bm.free(); g.data.update()
def bezel(pre=None):   # pre=0：不带收紧（自检用它确认除了故意的过盈以外零干涉）
    pre = PRE if pre is None else pre
    e = .5; f = prism(circle((0, 0), R_O), CHF, SK_END); boo(f, frus((0, 0), R_O-CHF, R_O, 0, CHF), 'UNION')
    boo(f, lathe([(R_OP+BEVW*(1+e/BEVD), -e), (R_OP, BEVD), (R_OP, LIPT+.1)]))
    boo(f, prism(circle((0, 0), SK_IN), LIPT, SK_END+e))
    w = prism(circle((0, 0), BZLIP+.9), LIPT, SEAT-.1); boo(w, prism(circle((0, 0), BZLIP), LIPT-e, SEAT)); boo(w, frus((0, 0), BZLIP, BZLIP+.5, SEAT-.5, SEAT+.1)); boo(f, w, 'UNION')   # 内唇：直壁套玻璃单边 0.3 + 后口 45° 导入斜角（玻璃落入自动对中）
    for a in LUG_A:
        w = LUG_W+ANG_CLR; g = prism(sector(a+(TURN7-2-w)/2, (TURN7-2+w)/2, SK_IN-.5, GR_OUT+.5), GR_Z0, SK_END)   # 横槽刀具从锁死端到进口里面为止（a-w … a+TURN7-2），远端落在进口那一刀里面，两刀的侧面不重合（也不落在 0° 接缝上）
        boo(g, lathe([(GR_OUT, GR_Z0-1), (GR_OUT, GR_Z1-(GR_OUT-SK_IN)), (SK_IN-.5, GR_Z1+.5)]), 'INTERSECT')             # 横槽：槽顶 45° 斜面，不悬空
        if pre > 0: tighten(g, a, pre)
        boo(f, g)
        boo(f, prism(sector(a+TURN7, LUG_W+ANG_CLR, SK_IN-.5, GR_OUT+.02), GR_Z0, SK_END+e))               # 进口
        r = prism(circle(pol(GR_OUT+BUMP_R-BUMP_H, a+BUMP_DA), BUMP_R), GR_Z0-.3, GR_Z1-(GR_OUT-SK_IN)-.1); boo(r, prism(circle((0, 0), GR_OUT+.3), GR_Z0-1, GR_Z1+1), 'INTERSECT'); boo(f, r, 'UNION')   # 防松凸筋（竖筋，从槽前壁长上来，顶是平的，不悬空）
    boo(f, prism(slot_poly(SLW), SLZ, SK_END+e))
    boo(f, prism(sector(-45, 8.5, SK_IN-1, R_O+1), 6.5, SK_END+e))   # -45° 直插口：裙边开窗（±8.5°≈16mm），直线缆直接插入直出，不用弯头绕底部；后座大敞口保留
    f.name = 'bezel'; return f
def body(wood=False):   # wood=True：木框版用，去掉卡扣凸块，前沿开磁铁坑
    e = .5
    if wood: b = prism(circle((0, 0), B_R), LIPT, B_T); boo(b, prism(circle((0, 0), RIM_IN), LIPT-e, SEAT))   # 木框版：留围玻璃前沿（木圈不定位玻璃）
    else: b = prism(circle((0, 0), B_R), SEAT+FE_CH, B_T); boo(b, frus((0, 0), B_R-FE_CH, B_R, SEAT, SEAT+FE_CH), 'UNION')                                                           # 打印版：正面做平，玻璃凸出、定位交给前圈内唇；朝下打印无悬空、无支撑
    boo(b, prism(circle((0, 0), HOLE_R), SEAT-.2, B_T+e))
    n = prism(rect(-NOTCH_X, NOTCH_X, -60, -10), SEAT-.2, B_T+e); boo(n, prism(circle((0, 0), NOTCH_R), SEAT-1, B_T+1), 'INTERSECT')
    for a in MAG_A: boo(n, prism(circle(pol(MAG_RR, a), MAG_D/2+2.02), SEAT-2, B_T+2))   # 磁铁柱优先：缺口不许切到磁铁座
    boo(b, n)
    cm, cn = cavity_parts(); cav = prism(cm+[cn], CAV_Z, B_T+e)
    for a in MAG_A: boo(cav, prism(circle(pol(MAG_RR, a), MAG_D/2+2.0), PAD_Z, B_T+1))   # 磁铁圆台：Ø9（壁厚 1.9 整圈兜住）
    boo(b, cav)
    boo(b, prism(sector((OPEN_A0+OPEN_A1)/2, (OPEN_A1-OPEN_A0)/2, 36.0, 55.0), OPEN_Z, B_T+e))     # 充电口大敞口（插头+线都从这出，不再单设出线槽）
    for a in MAG_A: boo(b, prism(circle(pol(MAG_RR, a), MAG_D/2+.1), B_T-HOLE7, B_T+e)); boo(b, prism(circle(pol(MAG_RR, a), MOUTH_R), B_T-MOUTH_D, B_T+e))   # 磁铁孔 + 放大的孔口
    if wood:
        for a in FM_A: boo(b, prism(circle(pol(FM_R, a), FM_HOLE), LIPT-e, LIPT+FM_BD))
    else:
        h = LUG_OUT-B_R
        for a in LUG_A:   # 菱形凸块：扇形块 ∩ 旋转体（前后 45° 斜面）
            g = prism(sector(a, LUG_W, B_R-.3, LUG_OUT+.5), LUG_Z0-1, LUG_Z1+1); boo(g, lathe([(B_R-.3, LUG_Z0-.3), (LUG_OUT, LUG_Z0+h), (LUG_OUT, LUG_Z1-h), (B_R-.3, LUG_Z1+.3)]), 'INTERSECT'); boo(b, g, 'UNION')
    b.name = 'body'; return b
def base():
    p = prism(circle((0, 0), PL_R), 0, PL_T)
    for a in MAG_A: boo(p, prism(circle(pol(MAG_RR, a), MAG_D/2+.1), -.5, PL_POCKET))
    boo(p, prism(rect(-3.5, 3.5, -60, -47), -.5, PL_T+.5))
    boo(p, prism(sector(-45, BREC_W, 34.0, 54.0), -.5, BREC_D))
    boo(p, prism(polyg([(-2.5, 56), (0, 52.5), (2.5, 56)]), -.5, PL_T+.5))
    p.name = 'base'; return p
def woodring():
    e = .5; f = prism(circle((0, 0), R_OW), CHF, SK_END); boo(f, frus((0, 0), R_OW-CHF, R_OW, 0, CHF), 'UNION')
    boo(f, lathe([(R_OP+BEVW*(1+e/BEVD), -e), (R_OP, BEVD), (R_OP, LIPT+.1)]))
    boo(f, prism(circle((0, 0), R_BW), LIPT, SK_END+e))
    boo(f, prism(slot_poly(SLW), SLZ, SK_END+e))
    for a in FM_A: boo(f, prism(circle(pol(FM_R, a), FM_HOLE), LIPT-FM_WD, LIPT+e))
    f.name = 'wood'; return f
def fmagnets(dz=0.):   # 木圈磁铁、后座前沿磁铁（dz：木圈往前挪多少，爆炸图用）
    m = mat('mg', (.75, .75, .78), .25, 1)
    return ([setm(prism(circle(pol(FM_R, a), FM_D/2), LIPT-FM_WD-dz, LIPT-FM_WD+FM_H-dz), m) for a in FM_A],
            [setm(prism(circle(pol(FM_R, a), FM_D/2), LIPT-FM_WD+FM_H, LIPT-FM_WD+2*FM_H), m) for a in FM_A])
def magnets(zp):
    m = mat('mg', (.75, .75, .78), .25, 1)
    return ([setm(prism(circle(pol(MAG_RR, a), MAG_D/2), B_T-HOLE7, B_T-HOLE7+MAG_H), m) for a in MAG_A],
            [setm(prism(circle(pol(MAG_RR, a), MAG_D/2), zp-1, zp+1), m) for a in MAG_A])
def manifold(o):
    bm = bmesh.new(); bm.from_mesh(o.data); bad = sum(not x.is_manifold for x in bm.edges); bm.free(); return bad
def ov(A, B):   # 两件的干涉体积。EXACT 在面贴面、近乎相切的位置偶尔给出破面结果（体积是乱的），这时换 MANIFOLD 求解器重算
    def cp(o): n = o.copy(); n.data = o.data.copy(); bpy.context.collection.objects.link(n); bpy.context.view_layer.update(); return n
    def run(solver):
        a, b = cp(A), cp(B); md = a.modifiers.new('b', 'BOOLEAN'); md.object = b; md.operation = 'INTERSECT'; md.solver = solver
        bpy.context.view_layer.objects.active = a; bpy.ops.object.modifier_apply(modifier='b'); bpy.data.objects.remove(b)
        bpy.context.view_layer.update(); has = len(a.data.polygons) > 0 and min(a.dimensions) > 1e-3   # 两件只是面贴面时交集是一张没有厚度的膜，不算干涉
        r = (abs(vol(a)) if has else 0, manifold(a) if has else 0); bpy.data.objects.remove(a); return r
    v, bad = run('EXACT')
    if bad: v, bad = run('MANIFOLD')
    return v

render.GLASS_Z = GZ
PZ = GZ+5.71+1.6                    # 插头中心 z（插口决定）
def big_plug():   # 查余量用的“胖”弯头：从插口往外 14.6、宽 13、厚 9，尾巴朝下 18 长、厚 7
    u = (.70711, -.70711); v = (-.70711, -.70711)
    q = lambda d, k: (u[0]*d+v[0]*k, u[1]*d+v[1]*k)
    head = prism(polyg([q(35.4, -6.5), q(50.0, -6.5), q(50.0, 6.5), q(35.4, 6.5)]), PZ-4.5, PZ+4.5)
    tail = prism(polyg([q(40.4, 0), q(48.4, 0), q(48.4, 18), q(40.4, 18)][::-1]), PZ-3.5, PZ+3.5)
    return head, tail
CABLE_P = [(18.7, -44.1), (9.0, -48.0), (1.2, -51.5), (1.2, -64.0)]
def cable(r=2.5, z0=9.8, z1=14.8):   # Ø5 的线：从尾巴末端走到出线槽
    L = []
    for (x0, y0), (x1, y1) in zip(CABLE_P, CABLE_P[1:]):
        dx, dy = x1-x0, y1-y0; n = math.hypot(dx, dy); nx, ny = -dy/n*r, dx/n*r
        pts = [(x0+nx, y0+ny), (x0-nx, y0-ny), (x1-nx, y1-ny), (x1+nx, y1+ny)]
        if (pts[1][0]-pts[0][0])*(pts[2][1]-pts[0][1])-(pts[1][1]-pts[0][1])*(pts[2][0]-pts[0][0]) < 0: pts = pts[::-1]
        L.append(prism(polyg(pts), z0, z1))
    for c in CABLE_P[1:-1]: L.append(prism(circle(c, r-.02), z0+.02, z1-.02))   # 转角圆柱略小一圈，免得和直段表面重合
    return L

if __name__ == '__main__':
    os.makedirs(OUT, exist_ok=True)
    for name, fn in (('前圈_bezel', bezel), ('后座_body', body), ('底座_base', base)):
        clear(); o = fn(); d = o.dimensions
        print('PART', name, 'vol', round(vol(o), 1), 'size', [round(x, 2) for x in d], 'nonmanifold', manifold(o)); stl(o, f'{OUT}/{name}.stl')

    clear(); bz = bezel(); bd = body(); bs = base(); bs.location.z = B_T; bpy.context.view_layer.update()
    names = ['玻璃', 'LCD', '下舌', '排线', '电路板']+['铜柱']*4+['USB座']*2
    S = screen(0); fm, pm = magnets(B_T); rep = []; worst = 0
    for n, o in list(zip(names, S))+[('插头', x) for x in plugs()]+[('胖插头', x) for x in big_plug()]+[('线', x) for x in cable()]+[('尾套', x) for x in tails()]+[('框磁铁', x) for x in fm]+[('座磁铁', x) for x in pm]:
        for k, q in (('前圈', bz), ('后座', bd), ('底座', bs)):
            if n == '座磁铁' and k == '底座': continue
            v = ov(o, q)
            if v > .01: rep.append((n, k, round(v, 3))); worst = max(worst, v)
    bz0 = bezel(0); bpy.context.view_layer.update(); v = ov(bd, bz0); bpy.data.objects.remove(bz0); rep.append(('后座', '前圈', round(v, 3))) if v > .01 else None; worst = max(worst, v)   # 不带收紧的前圈必须零干涉
    v = ov(bd, bs); rep.append(('后座', '底座', round(v, 3))) if v > .01 else None; worst = max(worst, v)
    print('OVERLAPS', rep); print('FIT worst', round(worst, 4))
    pv = round(ov(bd, bz), 3); bz.location.z = .09; bpy.context.view_layer.update(); print('PRELOAD 锁死位故意的过盈体积：名义位置', pv, ' 前圈贴住后座时', round(ov(bd, bz), 3), ' PRE', PRE); bz.location.z = 0; bpy.context.view_layer.update()
    print('glass_front', GZ, 'lip_gap', GAP, 'seat', round(SEAT, 2), 'plug_front', round(GZ+5.71+1.6-3.25, 2), 'plug_back', round(GZ+5.71+1.6+3.25, 2), 'pcb_back', round(GZ+5.71, 2), 'fpc_back', round(GZ+6.2, 2))
    for t in range(-int(TURN7), 1, 2):    # 前圈从进口位置（-20°）拧到锁住（0°）：中段是压防松筋，最后几度是收紧坡，0° 剩下的就是 PRELOAD
        bz.rotation_euler = (0, 0, math.radians(t)); bpy.context.view_layer.update(); print('TWIST', t, round(ov(bd, bz), 4))
    for dz in (-3, -2, -1):   # 前圈往后套的过程：对准进口时应为 0，没对准应被凸块挡住
        for t in (-TURN7, 0):
            bz.rotation_euler = (0, 0, math.radians(t)); bz.location.z = dz; bpy.context.view_layer.update(); print('SLIDE dz', dz, 'turn', t, round(ov(bd, bz), 4))
    bz.rotation_euler = (0, 0, 0); bz.location.z = 0

    RD = sys.argv[sys.argv.index('--')+1] if '--' in sys.argv else None
    if RD:
        K = lambda: mat('p', (.06, .06, .065), .5); BEZ = lambda: mat('bz', (.86, .84, .80), .55)
        def label35():
            txt = mat('t', (1, .95, .85), emit=2); c = bpy.data.curves.new('t', 'FONT'); c.body = '35°'; c.size = 26; c.align_x = 'CENTER'; c.align_y = 'CENTER'; c.extrude = .02; c.materials.append(txt)
            t = bpy.data.objects.new('t', c); bpy.context.collection.objects.link(t); t.location = (0, 0, GZ-.05); t.rotation_euler = (0, math.pi, 0)
        clear(); scene(); setm(bezel(), BEZ()); setm(body(), K()); screen(0); label35(); cam((.35, .25, -1), (0, 0, 7.5), 135); go('front.png')
        clear(); scene(); setm(bezel(), BEZ()); setm(body(), K()); screen(0); magnets(B_T); cam((-.35, .3, 1), (0, 0, 8), 135); go('rear.png')
        clear(); scene(1700, 900); setm(bezel(), BEZ()); screen(30); b = setm(body(), K()); b.location.z = 55; fm, pm = magnets(B_T+120)
        for o in fm: o.location.z += 55
        s = setm(base(), K()); s.location.z = B_T+120; cam((-1, .42, .75), (0, 0, 65), 340); go('explode.png')
        # 剖面：沿 90°（穿过一个卡扣）竖切，正对切面看。右边是正面，左边是墙。
        clear(); scene(1600, 1100)
        tape = mat('tape', (.95, .55, .1), .5)
        objs = [setm(bezel(), BEZ()), setm(body(), K())]+screen(0)
        s = setm(base(), K()); s.location.z = B_T; objs.append(s)
        tp = prism(circle((0, 0), 47.9), GZ+.7, SEAT); boo(tp, prism(circle((0, 0), HOLE_R+.3), 0, 9)); objs.append(setm(tp, tape))
        bpy.context.view_layer.update()
        for o in objs: boo(o, prism(rect(0, 90, -90, 90), -30, 40))
        cam((1, 0, 0), (0, 45, 8), 34); go('section.png')
        # 充电口特写：背面斜看右下角，装着胖插头和线（不装底座）
        clear(); scene(1400, 1000); setm(bezel(), BEZ()); setm(body(), K()); screen(0); magnets(B_T)
        pm = mat('pl', (.85, .42, .10), .5)
        for o in list(big_plug())+cable(): setm(o, pm)
        cam((-.25, .5, 1), (20, -34, 9), 100); go('port.png')
        json.dump(dict(W=1600, H=1100, S=34, rc=45, zc=8, GZ=GZ, SEAT=SEAT, LIPT=LIPT, B_T=B_T, LUG=[LUG_Z0, LUG_Z1, LUG_OUT]), open(f'{RD}/section.json', 'w'))
