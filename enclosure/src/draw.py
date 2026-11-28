import math, os, sys
from reportlab.pdfgen import canvas
from reportlab.lib.units import mm
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.lib.utils import ImageReader
from geom import *
pdfmetrics.registerFont(TTFont('F', '/System/Library/Fonts/Supplemental/Arial Unicode.ttf'))
RD = sys.argv[1]; OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
W, H = 420, 297; DATE = '2026-11-25'
class D:
    def __init__(s, path, title):
        s.c = canvas.Canvas(path, pagesize=(W*mm, H*mm)); s.c.setTitle(title); s.c.scale(mm, mm)
        s.st(.7); s.c.rect(10, 10, W-20, H-20)
    def st(s, w=.35, dash=None, col=(0, 0, 0)):
        s.c.setLineWidth(w); s.c.setDash(*(dash if dash else ([], 0))); s.c.setStrokeColorRGB(*col); s.c.setLineCap(0 if dash else 1)
    def thick(s): s.st(.5)
    def thin(s): s.st(.18)
    def hid(s): s.st(.22, ([2, 1], 0))
    def cen(s): s.st(.18, ([6, 1, 1, 1], 0))
    def line(s, a, b): s.c.line(*a, *b)
    def text(s, x, y, t, h=3.2, al='c', rot=0, col=(0, 0, 0)):
        s.c.saveState(); s.c.setFillColorRGB(*col); s.c.translate(x, y); s.c.rotate(rot); s.c.setFont('F', h*1.3)
        {'c': s.c.drawCentredString, 'l': s.c.drawString, 'r': s.c.drawRightString}[al](0, 0, t); s.c.restoreState()
    def dtext(s, x, y, t, h=3.2, al='c', rot=0):
        w = pdfmetrics.stringWidth(t, 'F', h*1.3); s.c.saveState(); s.c.translate(x, y); s.c.rotate(rot); s.c.setFillColorRGB(1, 1, 1)
        s.c.rect({'c': -w/2, 'l': 0, 'r': -w}[al]-.4, -.6, w+.8, h+1, fill=1, stroke=0); s.c.restoreState(); s.text(x, y, t, h, al, rot)
    def arrow(s, p, d, L=2.6):
        n = math.hypot(*d); u = (d[0]/n, d[1]/n); v = (-u[1], u[0]); P = s.c.beginPath(); P.moveTo(*p)
        for k in (1, -1): P.lineTo(p[0]-u[0]*L+k*v[0]*.42, p[1]-u[1]*L+k*v[1]*.42)
        P.close(); s.c.setFillColorRGB(0, 0, 0); s.c.drawPath(P, stroke=0, fill=1)
    def loop(s, L, o=(0, 0), k=1, mx=1, fill=None):
        P = s.c.beginPath(); first = True
        for g in L:
            pts = [g[1], g[2]]
            if g[0] == 'A':
                (cx, cy), r = g[3], g[4]; a0 = math.atan2(g[1][1]-cy, g[1][0]-cx); a1 = math.atan2(g[2][1]-cy, g[2][0]-cx)
                d = (a1-a0) % (2*math.pi) if g[5] else -((a0-a1) % (2*math.pi)); n = max(4, int(abs(d)*40))
                pts = [(cx+r*math.cos(a0+d*i/n), cy+r*math.sin(a0+d*i/n)) for i in range(n+1)]
            for i, p in enumerate(pts):
                q = (o[0]+mx*k*p[0], o[1]+k*p[1])
                if first: P.moveTo(*q); first = False
                elif i: P.lineTo(*q)
        s.c.drawPath(P, stroke=1, fill=0)
    def poly(s, pts, hatch=False, sp=2.2):
        P = s.c.beginPath(); P.moveTo(*pts[0])
        for p in pts[1:]: P.lineTo(*p)
        P.close()
        if hatch:
            s.c.saveState(); s.c.clipPath(P, stroke=0, fill=0); s.st(.13)
            x0, x1 = min(p[0] for p in pts), max(p[0] for p in pts); y0, y1 = min(p[1] for p in pts), max(p[1] for p in pts); h = y1-y0; x = x0-h
            while x < x1: s.c.line(x, y0, x+h, y1); x += sp
            s.c.restoreState()
            P = s.c.beginPath(); P.moveTo(*pts[0])
            for p in pts[1:]: P.lineTo(*p)
            P.close()
        s.thick(); s.c.drawPath(P, stroke=1, fill=0)
    def dimh(s, x0, x1, y, t, e0=None, e1=None, h=3.2, out=False, tx=None):
        s.thin()
        for x, e in ((x0, e0), (x1, e1)):
            if e is not None: s.line((x, e+(.8 if y > e else -.8)), (x, y+(1.2 if y > e else -1.2)))
        if out:
            s.line((x0-6, y), (x0, y)); s.line((x1, y), (x1+6, y)); s.line((x0, y), (x1, y)); s.arrow((x0, y), (1, 0)); s.arrow((x1, y), (-1, 0))
            if tx is None: s.dtext(x1+7, y-1.1, t, h, 'l')
            elif tx == 'L': s.dtext(x0-7, y-1.1, t, h, 'r')
            else: s.dtext((x0+x1)/2, y+1, t, h)
        else:
            s.line((x0, y), (x1, y)); s.arrow((x0, y), (-1, 0)); s.arrow((x1, y), (1, 0)); s.dtext((x0+x1)/2, y+1, t, h)
    def dimv(s, y0, y1, x, t, e0=None, e1=None, h=3.2, out=False, side=-1):
        s.thin()
        for y, e in ((y0, e0), (y1, e1)):
            if e is not None: s.line((e+(.8 if x > e else -.8), y), (x+(1.2 if x > e else -1.2), y))
        if out:
            s.line((x, y0-6), (x, y1+6)); s.arrow((x, y0), (0, 1)); s.arrow((x, y1), (0, -1)); s.dtext(x+1.5, y1+3, t, h, 'l')
        else:
            s.line((x, y0), (x, y1)); s.arrow((x, y0), (0, -1)); s.arrow((x, y1), (0, 1)); s.dtext(x-1, (y0+y1)/2, t, h, 'c', 90)
    def lead(s, tip, elbow, lines, al='l', h=3.1):
        s.thin(); s.line(tip, elbow); s.arrow(tip, (tip[0]-elbow[0], tip[1]-elbow[1])); n = max(pdfmetrics.stringWidth(t, 'F', h*1.3) for t in lines)
        d = 1 if al == 'l' else -1; s.line(elbow, (elbow[0]+d*(n+1), elbow[1]))
        for i, t in enumerate(lines): s.text(elbow[0]+d*.7, elbow[1]+1 if i == 0 else elbow[1]-4.4*i, t, h, al)
    def cross(s, o, r):
        s.cen(); s.line((o[0]-r, o[1]), (o[0]+r, o[1])); s.line((o[0], o[1]-r), (o[0], o[1]+r))
    def img(s, f, x, y, w, h=None): s.c.drawImage(ImageReader(f'{RD}/{f}'), x, y, w, h or w, mask='auto', preserveAspectRatio=True)
    def title(s, rows, name, no):
        x, y, w = 250, 10, 160; hh = 8; n = len(rows); s.st(.5); s.c.rect(x, y, w, hh*n+14)
        s.text(x+w/2-18, y+hh*n+4, name, 5.5); s.text(x+w-3, y+hh*n+4.5, no, 3.6, 'r'); s.thin()
        for i, r in enumerate(rows):
            yy = y+hh*(n-1-i); s.line((x, yy+hh), (x+w, yy+hh)); cw = w/len(r)
            for j, (a, b) in enumerate(r):
                if j: s.line((x+cw*j, yy), (x+cw*j, yy+hh))
                s.text(x+cw*j+1.5, yy+2.7, a, 2.6, 'l', col=(.35, .35, .35)); s.text(x+cw*j+14, yy+2.6, b, 3, 'l')
    def notes(s, x, y, t, lines, dy=5.1, h=3.1):
        s.text(x, y, t, 3.8, 'l')
        for i, l in enumerate(lines): s.text(x, y-6-dy*i, l, h, 'l')
    def save(s): s.c.showPage(); s.c.save()

def top_pts(): return [(0, R_OPEN+BEV_W), (0, R_OUT-CH), (CH, R_OUT), (T, R_OUT), (T, R_CAV), (Z_GL, R_CAV), (Z_GL, R_GL), (LIP, R_GL), (LIP, R_OPEN), (BEV, R_OPEN)]
def bot_pts(): return [(0, -(R_OPEN+BEV_W)), (0, -(R_OUT-CH)), (CH, -R_OUT), (SLOT_Z, -R_OUT), (SLOT_Z, -R_CAV), (Z_GL, -R_CAV), (Z_GL, -R_GL), (LIP, -R_GL), (LIP, -R_OPEN), (BEV, -R_OPEN)]
def frame_sheet():
    d = D(f'{OUT}/1-木框/frame_wood_图纸.pdf', '角度表外框（木）'); yc = 197
    o = (84, yc); d.cross(o, 65); d.thick()
    for r in (R_OUT, R_OPEN, R_OPEN+BEV_W): d.loop(circle((0, 0), r), o)
    d.thin(); d.loop(circle((0, 0), R_OUT-CH), o); d.hid(); d.loop(circle((0, 0), R_GL), o); d.loop(circle((0, 0), R_CAV), o)
    d.text(o[0], yc+84.5, '正面视图  1:1', 4)
    d.dimh(o[0]-R_OPEN, o[0]+R_OPEN, yc+66.5, 'Ø82.6 ±0.1 通孔', yc, yc); d.dimh(o[0]-R_OPEN-BEV, o[0]+R_OPEN+BEV_W, yc+72, 'Ø90.2（30° 斜口外沿）', yc, yc); d.dimh(o[0]-R_OUT, o[0]+R_OUT, yc+77.5, 'Ø112 ±0.2', yc, yc)
    d.lead((o[0]-R_OUT*math.cos(math.radians(42)), yc+R_OUT*math.sin(math.radians(42))), (19, yc+55), ['C1'], 'l')
    d.text(o[0], yc-70, '正面是完整圆环，无缺口', 3)
    d.st(.5)
    for s_ in (1, -1): d.line((o[0], yc+s_*62), (o[0], yc+s_*65))
    d.text(o[0]+3, yc+61.3, 'A', 4); d.text(o[0]+3, yc-64.7, 'A', 4)
    x0 = 170; d.thin()
    for z, r in ((0, R_OPEN+BEV_W), (BEV, R_OPEN), (LIP, R_OPEN), (Z_GL, R_GL), (T, R_CAV)): d.line((x0+z, yc-r), (x0+z, yc+r))
    d.cen(); d.line((x0-4, yc), (x0+T+4, yc))
    for P in (top_pts(), bot_pts()): d.poly([(x0+z, yc+r) for z, r in P], True, 1.6)
    d.thick(); d.line((x0+SLOT_Z, yc-R_OUT), (x0+T, yc-R_OUT)); d.line((x0+T, yc-R_OUT), (x0+T, yc-R_CAV)); d.thin(); d.line((x0+SLOT_Z, yc-R_CAV), (x0+T, yc-R_CAV))
    d.text(x0+7.5, yc+83, 'A-A  1:1', 4); d.dimh(x0, x0+T, yc+69, '15 ±0.2', yc+R_OUT, yc+R_OUT); d.text(x0-3, yc+2, '正面', 3, 'r'); d.text(x0+T+2, yc+2, '背面', 3, 'l')
    for nm, yy in (('B', yc+49), ('C', yc-49)):
        d.thin(); d.c.ellipse(x0-6, yy-15, x0+T+6, yy+15); d.text(x0+T+8, yy+8, nm, 4)
    o = (270, yc); d.cross(o, 65); d.thick(); om, on = ring_parts(R_OUT); cm, cn = cavity_parts(); sr, sl = on[2], on[1]
    d.loop(om, o); d.loop(cm, o); d.loop(circle((0, 0), R_GL), o); d.loop(circle((0, 0), R_OPEN), o); d.loop([('L', sr, cn[2])], o); d.loop([('L', sl, cn[1])], o); d.thin(); d.loop([cn], o); d.thick()
    for h in holes(): d.loop(h, o)
    d.cen(); d.loop(circle((0, 0), PCD_R), o)
    for a in HOLE_ANG: d.line((o[0], yc), (o[0]+62*math.cos(math.radians(a)), yc+62*math.sin(math.radians(a))))
    d.text(o[0], yc+83, '背面视图  1:1', 4); d.dimh(o[0]-R_CAV, o[0]+R_CAV, yc+67, 'Ø98 背腔', yc, yc); d.dimh(o[0]-R_GL, o[0]+R_GL, yc+73, 'Ø96.6  +0.2/0 玻璃槽', yc, yc)
    d.lead((o[0]+pol(PCD_R, 248)[0], yc+pol(PCD_R, 248)[1]), (196, 135), ['4×Ø2.4 盲孔 深9，在 Ø104 圆上', '上面两个 45°，下面两个 68°，±0.1'], 'l', 2.8)
    d.lead((o[0]+pol(R_REL, -38)[0], yc+pol(R_REL, -38)[1]), (320, yc-28), ['USB 口旁加深', 'Ø101，深 10', '13°–64.5° 左右各一段', '内角允许 R≤2'], 'l', 2.8)
    d.thin(); d.line((o[0], yc), (o[0]+pol(54, -13)[0], yc+pol(54, -13)[1])); d.line((o[0], yc), (o[0]+pol(54, -64.5)[0], yc+pol(54, -64.5)[1]))
    for rr, aa in ((44, -13), (36, -64.5), (26, -68)): d.loop([arc(pol(rr, aa), pol(rr, 0), (0, 0), rr)], o); q_ = pol(rr, aa*.55); d.dtext(o[0]+q_[0], yc+q_[1]-1, '%g°' % -aa, 2.6)
    d.dimh(o[0]-SLOT_W, o[0]+SLOT_W, yc-68, '出线槽 宽 6，深 7（从背面量）', yc-R_OUT, yc-R_OUT, out=True)
    d.thin(); d.loop([arc(pol(30, 0), pol(30, 45), (0, 0), 30)], o); p = pol(32, 20); d.text(o[0]+p[0], yc+p[1]-1, '45°', 3, 'l')
    d.img('front.png', 348, 224, 56); d.img('rear.png', 348, 161, 56); d.text(376, 220, '正面立体图', 3); d.text(376, 157, '背面立体图', 3)
    k = 4; fb = 46
    ox = 52; fy = lambda r: fb+(r-R_OPEN)*k; Y = fy(R_OUT)
    d.poly([(ox+z*k, fy(r)) for z, r in top_pts()], True, 3); d.text(ox+30, 119, 'B 处放大  4:1', 4)
    d.dimh(ox, ox+T*k, Y+4, '15', Y, Y); d.dimh(ox, ox+LIP*k, fb-7, '3.0 ±0.1', fy(R_OPEN+BEV_W), fb, out=True, tx='L'); d.dimh(ox, ox+BEV*k, fb-14, '2.2', fy(R_OPEN+BEV_W), fb, out=True, tx='L')
    d.dimh(ox, ox+Z_GL*k, fb-21, '5.0 ±0.1', fy(R_OPEN+BEV_W), fy(R_GL), out=True)
    for r, xe, s in ((R_OPEN, BEV, 'Ø82.6'), (R_OPEN+BEV_W, 0, 'Ø90.2')): d.thin(); d.line((ox+xe*k-.8, fy(r)), (ox-9, fy(r))); d.text(ox-10, fy(r)-1, s, 3, 'r')
    for r, z, s in ((R_GL, Z_GL, 'Ø96.6'), (R_CAV, T, 'Ø98'), (R_OUT, T, 'Ø112')): d.thin(); d.line((ox+z*k+.8, fy(r)), (ox+T*k+6, fy(r))); d.text(ox+T*k+7, fy(r)-1-(2 if r == R_GL else 0), s, 3, 'l')
    d.lead((ox+1.6, Y-2.4), (ox-12, Y+3), ['C1'], 'l'); m = (ox+BEV*k/2, fy(R_OPEN+BEV_W/2)); d.lead(m, (ox-14, m[1]), ['30°（与正面）'], 'r', 2.7)
    d.text(ox+T*k-34, fy(44.2), '压边（口部直边 0.8）', 3, 'l'); d.thin(); d.line((ox+T*k-35, fy(44.2)+1), (ox+2.6*k, fy(43.6)))
    ox = 168; fy = lambda r: fb+(r+R_OUT)*k
    d.poly([(ox+z*k, fy(r)) for z, r in bot_pts()], True, 3); d.text(ox+30, 119, 'C 处放大  4:1', 4); d.thick(); d.line((ox+SLOT_Z*k, fb), (ox+T*k, fb)); d.line((ox+T*k, fb), (ox+T*k, fy(-R_OPEN))); d.thin(); d.line((ox+SLOT_Z*k, fy(-R_CAV)), (ox+T*k, fy(-R_CAV)))
    d.dimh(ox+SLOT_Z*k, ox+T*k, fb-7, '7', fb, fb); d.dimh(ox, ox+SLOT_Z*k, fb-7, '8', fb, None); d.text(ox+SLOT_Z*k+14, fy(-53), '出线槽', 3)
    d.notes(250, 120, '技术要求', ['1. 黑胡桃或白橡实木，含水率 8–12%，整块 CNC，不拼板、无结疤。', '2. Ø82.6 口部直边只有 0.8 厚，不许崩边、裂纹；内口磨圆 R0.3。', '3. Ø82.6、Ø96.6、Ø98、Ø104 孔位圆必须同心，偏差 ≤0.15。', '4. Ø96.6 槽和背腔先保证尺寸再薄涂，不许堆漆。', '5. 出线槽在正下方；缺口朝下时木纹为水平方向。', '6. Ø2.4 是自攻螺丝引孔，不攻牙；外露棱边倒钝 0.3。', '7. 未注公差 ±0.2。以本图为准，与 STEP 不一致先联系。', '8. 先做 1 件样品，试装合格再做其余。'], 4.9, 2.9)
    d.title([[('材料', '黑胡桃或白橡实木，整块'), ('表面', '哑光木蜡油')], [('数量', '样品 1 件 / 共 2 件'), ('单位', 'mm')], [('比例', '1:1（A3，局部 4:1）'), ('日期', DATE+'  V5')], [('模型', 'frame_wood.step'), ('投影', '视图名称见各图上方')]], '角度表外框（木）', 'YANU-01'); d.save()
def plate_sheet():
    d = D(f'{OUT}/2-背板/back_plate_图纸.pdf', '角度表背板'); o = (110, 190); yc = o[1]; d.cross(o, 64); d.thick(); d.loop(plate_outer(), o)
    for l in plate_cuts(): d.loop(l, o)
    d.cen(); d.loop(circle((0, 0), PCD_R), o)
    for a in HOLE_ANG[:1]: d.line(o, (o[0]+pol(70, a)[0], yc+pol(70, a)[1]))
    d.line(o, (o[0]+pol(70, 33)[0], yc+pol(70, 33)[1])); d.line((o[0]+64, yc), (o[0]+78, yc))
    d.text(o[0], yc+84, '从背面看  1:1（上下如图）', 4); d.dimh(o[0]-P_R, o[0]+P_R, yc+74, 'Ø110 ±0.2', yc, yc)
    d.thin(); d.loop([arc(pol(66, 33), pol(66, 45), (0, 0), 66)], o); d.loop([arc(pol(72, 0), pol(72, 33), (0, 0), 72)], o); q = pol(67.5, 37); d.text(o[0]+q[0], yc+q[1]-1, '12°', 3, 'l'); q = pol(73.5, 12); d.text(o[0]+q[0], yc+q[1]-1, '33°', 3, 'l')
    d.lead((o[0]+pol(PCD_R-BAY_S, 42)[0], yc+pol(PCD_R-BAY_S, 42)[1]), (190, yc+56), ['4 处边缘卡口，尺寸见放大图', '进口中心在 33° 123° 236° 280°'], 'l', 2.9)
    d.lead((o[0]+CABLE[0]+7.07, yc+CABLE[1]-7.07), (o[0]+74, yc-34), ['Ø20 过线孔'], 'l', 2.9)
    d.lead((o[0]+pol(PCD_R, 300)[0], yc+pol(PCD_R, 300)[1]), (o[0]+42, yc-66), ['Ø104 圆（卡口中心线）'], 'l', 2.9)
    d.lead((o[0]+BOOT[0]-4.6, yc+BOOT[1]-4.6), (20, yc-62), ['Ø13 通孔，对着 BOOT 键'], 'l', 2.9)
    d.lead((o[0]-18-.85, yc-25.56-.85), (60, yc-74), ['4×Ø2.4 通孔（M2 铜柱），孔位 ±0.1'], 'l', 2.9)
    d.dimh(o[0]-KEY_X, o[0]+KEY_X, yc+66, '60', yc+KEY_Y+8.5, yc+KEY_Y+8.5); d.dimh(o[0]-29.5, o[0]+29.5, yc+4.5, '59', yc+14, yc+14); d.dimh(o[0]-18, o[0]+18, yc-34, '36', yc-27, yc-27)
    d.dimh(o[0]+BOOT[0], o[0], yc-15, '41.5', yc+BOOT[1], None); d.dimh(o[0], o[0]+CABLE[0], yc-15, '38.5', yc, yc)
    d.dimv(yc, yc+BOOT[1], o[0]-74, '8.6', o[0], o[0]+BOOT[0], out=True); d.dimv(yc, yc+KEY_Y, o[0]+13, '27.5', None, o[0]+KEY_X); d.dimv(yc, yc+15.14, o[0]-12, '15.14', None, o[0]-28, h=2.8); d.dimv(yc-25.56, yc, o[0]-7, '25.56', o[0]-17, None, h=2.8)
    # 卡口放大：把 a=0 的卡口转正画
    k = 4; c = (262, 206); P = (c[0]-PCD_R*k, c[1]); s, L, f = bite(0)
    d.thick(); d.loop(L, P, k); d.loop([arc(f, pol(P_R, 9), (0, 0), P_R)], P, k); d.loop([arc(pol(P_R, -23), s, (0, 0), P_R)], P, k)
    d.hid(); d.loop([arc(s, f, (0, 0), P_R)], P, k); d.cen(); d.loop([arc(pol(PCD_R, -18), pol(PCD_R, 6), (0, 0), PCD_R)], P, k); d.line((c[0]-20, c[1]), (c[0]+26, c[1])); e = pol(PCD_R*k, -TURN); E = (P[0]+e[0], P[1]+e[1]); u = pol(1, -TURN); d.line((E[0]-24*u[0], E[1]-24*u[1]), (E[0]+24*u[0], E[1]+24*u[1]))
    d.text(c[0], yc+74, '卡口放大  4:1（4 处相同，朝外敞开）', 4); g = pol(BAY_E*k, 200); d.lead((E[0]+g[0], E[1]+g[1]), (E[0]-28, E[1]-22), ['R3.8 螺丝头进口'], 'r'); g = pol(BAY_S*k, 135); d.lead((c[0]+g[0], c[1]+g[1]), (c[0]-24, c[1]+18), ['R1.6 锁住位置'], 'r')
    g = pol((PCD_R-BAY_S)*k, -4.5); d.lead((P[0]+g[0], P[1]+g[1]), (c[0]-28, c[1]-12), ['R50.4（Ø100.8）'], 'r'); d.text(c[0]+22, c[1]-20, '两中心夹 12°', 3, 'l'); d.text(c[0]+16, c[1]+26, '虚线 Ø110', 3, 'l')
    k = 4; p = (362, 112); d.thick(); d.loop(keyhole(0), (p[0], p[1]-KEY_Y*k), k); d.cen(); d.line((p[0]-24, p[1]), (p[0]+24, p[1])); d.line((p[0], p[1]-22), (p[0], p[1]+38)); d.line((p[0]-12, p[1]+KEY_UP*k), (p[0]+24, p[1]+KEY_UP*k))
    d.text(p[0], p[1]+53, '挂孔放大  4:1（2 处相同）', 4); d.lead((p[0]+KEY_R*k*.7071, p[1]-KEY_R*k*.7071), (p[0]+22, p[1]-22), ['Ø9'], 'l'); d.dimh(p[0]-KEY_S*k, p[0]+KEY_S*k, p[1]+44, '4.5', p[1]+24, p[1]+24); d.dimv(p[1], p[1]+KEY_UP*k, p[0]+23, '5.5', p[0]+19, p[0]+19)
    d.img('plate.png', 335, 175, 70)
    d.thick(); d.c.rect(55, 92, 110, 3); d.text(110, 98, '侧面：厚 3', 3.5)
    d.notes(25, 70, '技术要求', ['1. 激光切割，直接用 back_plate.dxf（1:1，mm）。', '2. 必须用非金属，金属会挡无线信号。', '3. 切边去毛刺；Ø20 过线孔两面磨圆，不许割线；卡口内角不许有裂纹。', '4. 未注公差 ±0.2，卡口和 M2 孔位 ±0.1。', '5. 有正反面：按本图（从背面看）方向切，不许镜像。'])
    d.title([[('材料', '哑光黑亚克力（PMMA）'), ('厚度', '3 mm')], [('数量', '样品 1 件 / 共 2 件'), ('单位', 'mm')], [('比例', '1:1（A3）'), ('日期', DATE+'  V5')], [('文件', 'back_plate.dxf / .step'), ('工艺', '激光切割')]], '角度表背板', 'YANU-02'); d.save()
def asm_sheet():
    d = D(f'{OUT}/0-总装图.pdf', '角度表总装'); d.img('explode.png', 15, 172, 215, 102); d.text(118, 278, '爆炸图（从背后看）：木框 → 屏 → 背板', 4); d.img('asm.png', 232, 192, 82); d.text(273, 186, '装好的样子（画面为示意）', 3.2)
    d.img('lock0.png', 316, 218, 44); d.img('lock1.png', 360, 218, 44); d.text(338, 213, '① 先偏 12° 放进去', 2.9); d.text(382, 213, '② 顺时针转到位', 2.9); d.text(360, 206, '③ 再拧紧 4 颗螺丝锁住（都从背面看）', 2.9)
    k = 1.15; x0 = 56; yc = 92; X = lambda z: x0+z*k*2; Y = lambda r: yc+r*k
    for P in (top_pts(), bot_pts()): d.poly([(X(z), Y(r)) for z, r in P], True, 1.6)
    def bx(z0, z1, r0, r1, col): d.c.setFillColorRGB(*col); d.st(.2); d.c.rect(X(z0), Y(r0), X(z1)-X(z0), Y(r1)-Y(r0), fill=1, stroke=1)
    o = GLASS_Z; bx(o, o+.7, -47.93, 47.93, (.1, .1, .1)); bx(o+.7, o+3.66, -39.2, 38.4, (.75, .75, .78)); bx(o+4.11, o+5.71, -30, 35.5, (.2, .35, .65)); bx(o+1.5, o+6.2, -44.53, -39.3, (.25, .25, .25))
    for r in (15.14, -25.56): bx(o+5.71, o+STANDOFF, r-2, r+2, (.8, .65, .3)); bx(o+STANDOFF, T, r-2, r+2, (.93, .93, .9)); bx(T+P_T, T+P_T+1.4, r-1.9, r+1.9, (.6, .6, .6))
    bx(T, T+P_T, -P_R, P_R, (.35, .35, .35)); d.text(110, Y(60)+5, '剖面（厚度方向放大 2 倍）', 3.4)
    for tip, yy, t in (((2, 43), 47, '30° 斜口；可见黑圈 6，给手指留余量'), ((4.1, 28), 35, '玻璃，离压边 0.3，不受压、不粘胶'), ((12, 15.14), 23, '屏自带 M2 铜柱'), ((14, 15.14), 11, '尼龙垫柱 2.0'), ((18.8, -25.56), -14, 'M2×8 螺丝'), ((16.5, -40), -28, '背板 3'), ((8, -42), -42, '排线')):
        d.thin(); d.line((X(tip[0]), Y(tip[1])), (118, Y(yy))); d.text(119, Y(yy)-1, t, 3, 'l')
    d.dimh(X(0), X(T+P_T), Y(-R_OUT)-7, '总厚 18', Y(-R_OUT), Y(-P_R))
    d.notes(195, 174, '一套要的零件（没有双面胶）', ['木框 1 个（YANU-01）；背板 1 块（YANU-02）', '屏：微雪 ESP32-S3-Touch-LCD-2.8C（触控版，玻璃 Ø95.86）', 'M2×8 圆头机牙螺丝 4 颗 + M2 尼龙垫柱 4 个（内孔 2、外径 ≤4.5、高 2.0）', '圆头带垫自攻螺丝（PWA）M3×10 4 颗：垫径 6.5–7.2，头加垫高 ≤2.8，螺杆 ≤3.0', '线：USB-A 转 Type-C，C 头 90° 侧弯：伸出 ≤13、厚 ≤6.5、尾套宽 ≤7 长 ≤15、线径 ≤4', '墙上：M4 圆头木螺丝 2 颗（头径 ≤8）；背板贴 4 个 3 厚胶脚垫'], 4.9, 2.9)
    d.notes(195, 136, '安装顺序', ['1. 4 颗自攻螺丝拧进木框背面，头底离木面留 3.3，先不拧到底。', '2. 垫柱放在屏的 4 个铜柱上，盖背板，拧 4 颗 M2（轻轻拧紧即可）。', '3. 弯头插印着 UART 的口（背面看右下）。明线走木框下方槽；暗线：A 头先穿背板 Ø20 孔再穿墙。', '4. 屏连背板一起从背面放进木框：先偏 12°，让 4 颗螺丝头对准边缘缺口，再顺时针转到底。', '5. 确认画面不歪、玻璃没顶住压边，拧紧 4 颗自攻螺丝，挂墙。', '6. 要拆：4 颗各松半圈，逆时针转 12°，整块拿出，不用拆螺丝。'], 4.9, 2.9)
    q, k = (222, 46), .4; M = lambda x, y: (q[0]+k*x, q[1]+k*y); d.hid(); d.loop(circle((0, 0), R_OUT), q, k); d.cen(); d.line(M(-64, 0), M(64, 0)); d.line(M(0, -64), M(0, 64)); d.thick()
    ky = KEY_Y+KEY_UP; cx = -CABLE[0]
    for x in (KEY_X, -KEY_X): d.loop(circle((x, ky), 2), q, k)
    d.loop(circle((cx, 0), 11), q, k); d.text(q[0], q[1]+29, '墙上打孔（正对墙看；Ø22 孔暗线才要）', 2.8)
    d.dimh(M(-KEY_X, 0)[0], M(KEY_X, 0)[0], M(0, 46)[1], '60', M(0, ky)[1], M(0, ky)[1], h=2.4); d.dimh(M(cx, 0)[0], M(0, 0)[0], M(0, -30)[1], '38.5', M(0, 0)[1], None, h=2.4); d.dimv(M(0, 0)[1], M(0, ky)[1], M(46, 0)[0], '33', None, M(KEY_X, 0)[0], h=2.4); d.lead(M(cx-7, -9), (M(cx, 0)[0]-9, M(0, -44)[1]), ['Ø22 穿墙'], 'r', 2.5)
    d.text(262, 58, '屏尺寸来自微雪官方图纸 2024-12-26；非触控版装不上这个框。', 3, 'l', col=(.7, 0, 0))
    d.title([[('用途', '角度表屏幕外框'), ('总尺寸', 'Ø112 × 18')], [('数量', '先装 1 套，共 2 套'), ('单位', 'mm')], [('比例', '示意'), ('日期', DATE+'  V5')]], '角度表总装', 'YANU-00'); d.save()
# ---------- DXF R12 ----------
def dxf(path, layers, notes):
    o = ['0', 'SECTION', '2', 'HEADER', '9', '$ACADVER', '1', 'AC1009', '9', '$INSUNITS', '70', '4', '0', 'ENDSEC', '0', 'SECTION', '2', 'TABLES', '0', 'TABLE', '2', 'LAYER', '70', str(len(layers)+1)]
    for i, n in enumerate(list(layers)+['NOTE']): o += ['0', 'LAYER', '2', n, '70', '0', '62', str(7 if i == 0 else i % 6+1), '6', 'CONTINUOUS']
    o += ['0', 'ENDTAB', '0', 'ENDSEC', '0', 'SECTION', '2', 'ENTITIES']; f = lambda v: '%.5f' % v
    for n, loops in layers.items():
        for L in loops:
            if len(L) == 2 and all(g[0] == 'A' for g in L) and L[0][3:5] == L[1][3:5] and abs(L[0][1][0]-L[1][2][0]) < 1e-9:
                o += ['0', 'CIRCLE', '8', n, '10', f(L[0][3][0]), '20', f(L[0][3][1]), '40', f(L[0][4])]; continue
            for g in L:
                if g[0] == 'L': o += ['0', 'LINE', '8', n, '10', f(g[1][0]), '20', f(g[1][1]), '11', f(g[2][0]), '21', f(g[2][1])]
                else:
                    p, q = (g[1], g[2]) if g[5] else (g[2], g[1]); a = lambda t: math.degrees(math.atan2(t[1]-g[3][1], t[0]-g[3][0])) % 360
                    o += ['0', 'ARC', '8', n, '10', f(g[3][0]), '20', f(g[3][1]), '40', f(g[4]), '50', f(a(p)), '51', f(a(q))]
    for i, t in enumerate(notes): o += ['0', 'TEXT', '8', 'NOTE', '10', '-60', '20', f(-75-6*i), '40', '3.5', '1', t]
    open(path, 'w').write('\r\n'.join(o+['0', 'ENDSEC', '0', 'EOF', '']))
def all_dxf():
    cm, cn = cavity_parts(); om, on = ring_parts(R_OUT); sr, sl, sr2, sl2 = on[2], on[1], cn[2], cn[1]; C = lambda r: [circle((0, 0), r)]
    dxf(f'{OUT}/1-木框/frame_wood.dxf', {'OUTER_D112': C(R_OUT), 'THROUGH_D82_6': C(R_OPEN), 'FRONT_BEVEL_30DEG_D90_2': C(R_OPEN+BEV_W), 'REAR_POCKET_D96_6_TO_LIP_3_0': C(R_GL), 'REAR_CAVITY_D98_RELIEF_D101_DEEP10': [cm+[cn]],
        'REAR_SLOT_DEEP7': [[on, ('L', sr, sr2), rev([cn])[0], ('L', sl2, sl)]], 'REAR_HOLE_D2_4_DEEP9': holes()}, ['UNIT MM 1:1, VIEW FROM REAR, THICKNESS 15', 'DEPTHS PER LAYER NAME. SEE PDF. PDF DIMENSIONS GOVERN.'])
    dxf(f'{OUT}/2-背板/back_plate.dxf', {'CUT': [plate_outer()]+plate_cuts()}, [])
if __name__ == '__main__': frame_sheet(); plate_sheet(); asm_sheet(); all_dxf()
