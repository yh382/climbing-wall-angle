# V7 木框版的木圈：给工厂的 STEP、DXF、PDF 图纸。尺寸必须和 v7.py 一致（体积和 Blender 的 STL 对一下）。
# python3 wood7_cad.py <渲染目录，里面要有 ring_front.png / ring_rear.png>
import sys, os, math
RD = sys.argv[1]; sys.argv = [sys.argv[0], RD]
from geom import pol, arc, circle, rev
from step import Solid, flat, wall, cone, to3, r3, write
from build import split_v, vol, cz
from draw import D, dxf
OUT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '7-V7-木框版'))
DATE = '2026-11-28'
# ---- 与 v7.py 相同 ----
R_OW, CHF = 57.0, 1.0
R_OP = 70.64/2+4.0; BEVD = BEVW = 2.2; LIPT = 3.0
R_BW, SK_END = 53.7, 14.8
SLW, SLZ = 4.0, 7.5
FM_R, FM_HOLE, FM_WD = 50.8, 1.6, 1.2
FM_A = [350, 40, 90, 140, 190, 240]
def rp(R, w):   # 圆周在出线槽处断开
    O = (0, 0); ys = -math.sqrt(R*R-w*w); sr, sl = (w, ys), (-w, ys); e, ww = (R, 0.), (-R, 0.)
    return [arc(sr, e, O, R), arc(e, ww, O, R), arc(ww, sl, O, R)], arc(sl, sr, O, R)
def holes(): return [circle(pol(FM_R, a), FM_HOLE) for a in FM_A]
def ring():
    O = (0, 0); S = Solid(); C = lambda r: circle(O, r)
    oc, cir, face, op = C(R_OW), C(R_OW-CHF), C(R_OP+BEVW), C(R_OP)
    flat(S, 0., False, [cir, rev(face)])
    for g0, g1 in zip(cir, oc): cone(S, g0, 0., g1, CHF)
    for g0, g1 in zip(rev(face), rev(op)): cone(S, g0, 0., g1, BEVD)
    for g in rev(op): wall(S, g, BEVD, LIPT)
    om, on = rp(R_OW, SLW); bm, bn = rp(R_BW, SLW); sr, sl, sr2, sl2 = on[2], on[1], bn[2], bn[1]; e, w = (R_OW, 0.), (-R_OW, 0.)
    flat(S, LIPT, True, [bm+[bn], rev(op)]+[rev(h) for h in holes()])
    for h in holes():
        for g in rev(h): wall(S, g, LIPT-FM_WD, LIPT)
        flat(S, LIPT-FM_WD, True, [h])
    for g in rev(bm): wall(S, g, LIPT, SK_END)
    wall(S, rev([bn])[0], LIPT, SLZ); split_v(S, sr2, LIPT, SLZ, SK_END); split_v(S, sl2, LIPT, SLZ, SK_END)
    wall(S, oc[0], CHF, SK_END)
    S.face(('CYL', (0, 0, CHF), R_OW), True, [[to3([oc[1]], CHF)[0], ('L', (*e, CHF), (*e, SK_END)), r3(to3([om[0]], SK_END))[0], ('L', (*sr, SK_END), (*sr, SLZ)),
            r3(to3([on], SLZ))[0], ('L', (*sl, SLZ), (*sl, SK_END)), r3(to3([om[2]], SK_END))[0], ('L', (*w, SK_END), (*w, CHF))]])
    flat(S, SLZ, True, [[on, ('L', sr, sr2), rev([bn])[0], ('L', sl2, sl)]])
    wall(S, ('L', sr2, sr), SLZ, SK_END); wall(S, ('L', sl, sl2), SLZ, SK_END)
    flat(S, SK_END, True, [om+[('L', sl, sl2)]+rev(bm)+[('L', sr2, sr)]])
    return S

def top_pts():   # 过正上方（90°，有一个磁铁孔）的截面轮廓 (z, r)
    a, b = FM_R-FM_HOLE, FM_R+FM_HOLE; zh = LIPT-FM_WD
    return [(0, R_OP+BEVW), (0, R_OW-CHF), (CHF, R_OW), (SK_END, R_OW), (SK_END, R_BW), (LIPT, R_BW), (LIPT, b), (zh, b), (zh, a), (LIPT, a), (LIPT, R_OP), (BEVD, R_OP)]
def bot_pts():   # 过正下方出线槽
    return [(0, -(R_OP+BEVW)), (0, -(R_OW-CHF)), (CHF, -R_OW), (SLZ, -R_OW), (SLZ, -R_BW), (LIPT, -R_BW), (LIPT, -R_OP), (BEVD, -R_OP)]
def sheet():
    d = D(f'{OUT}/木圈_图纸.pdf', '角度表木圈（V7 木框版）'); yc = 197
    o = (84, yc); d.cross(o, 66); d.thick()
    for r in (R_OW, R_OP, R_OP+BEVW): d.loop(circle((0, 0), r), o)
    d.thin(); d.loop(circle((0, 0), R_OW-CHF), o); d.hid(); d.loop(circle((0, 0), R_BW), o)
    d.text(o[0], yc+85, '正面视图  1:1', 4)
    d.dimh(o[0]-R_OP, o[0]+R_OP, yc+66.5, 'Ø78.64 ±0.1 通孔', yc, yc); d.dimh(o[0]-R_OP-BEVW, o[0]+R_OP+BEVW, yc+72, 'Ø83.04（45° 斜口外沿）', yc, yc); d.dimh(o[0]-R_OW, o[0]+R_OW, yc+78, 'Ø114 ±0.2', yc, yc)
    d.lead((o[0]-R_OW*math.cos(math.radians(42)), yc+R_OW*math.sin(math.radians(42))), (19, yc+56), ['C1'], 'l')
    d.text(o[0], yc-71, '正面是完整圆环，无孔无缺口', 3)
    d.st(.5)
    for s_ in (1, -1): d.line((o[0], yc+s_*63), (o[0], yc+s_*66))
    d.text(o[0]+3, yc+62.3, 'A', 4); d.text(o[0]+3, yc-65.7, 'A', 4)
    x0 = 172; d.thin()
    for z, r in ((0, R_OP+BEVW), (BEVD, R_OP), (LIPT, R_OP), (SK_END, R_BW)): d.line((x0+z, yc-r), (x0+z, yc+r))
    d.cen(); d.line((x0-4, yc), (x0+SK_END+4, yc))
    for P in (top_pts(), bot_pts()): d.poly([(x0+z, yc+r) for z, r in P], True, 1.6)
    d.thick(); d.line((x0+SLZ, yc-R_OW), (x0+SK_END, yc-R_OW)); d.line((x0+SK_END, yc-R_OW), (x0+SK_END, yc-R_BW)); d.thin(); d.line((x0+SLZ, yc-R_BW), (x0+SK_END, yc-R_BW))
    d.text(x0+7.5, yc+84, 'A-A  1:1', 4); d.dimh(x0, x0+SK_END, yc+70, '14.8 ±0.2', yc+R_OW, yc+R_OW); d.text(x0-3, yc+2, '正面', 3, 'r'); d.text(x0+SK_END+2, yc+2, '背面', 3, 'l')
    for nm, yy in (('B', yc+50), ('C', yc-50)):
        d.thin(); d.c.ellipse(x0-6, yy-15, x0+SK_END+6, yy+15); d.text(x0+SK_END+8, yy+8, nm, 4)
    # 背面视图
    o = (272, yc); d.cross(o, 66); d.thick(); om, on = rp(R_OW, SLW); bm, bn = rp(R_BW, SLW); sr, sl = on[2], on[1]
    d.loop(om, o); d.loop(bm, o); d.loop(circle((0, 0), R_OP), o); d.loop([('L', sr, bn[2])], o); d.loop([('L', sl, bn[1])], o); d.thin(); d.loop([bn], o); d.thick()
    for h in holes(): d.loop(h, o)
    d.cen(); d.loop(circle((0, 0), FM_R), o)
    for a in FM_A: d.line((o[0], yc), (o[0]+62*math.cos(math.radians(a)), yc+62*math.sin(math.radians(a))))
    d.text(o[0], yc+84, '背面视图  1:1（出线槽朝下）', 4)
    d.dimh(o[0]-R_BW, o[0]+R_BW, yc+68, 'Ø107.4 +0.2/0 内孔，深 11.8', yc, yc); d.dimh(o[0]-R_OW, o[0]+R_OW, yc+76, 'Ø114', yc, yc)
    d.lead((o[0]+pol(FM_R, 350)[0], yc+pol(FM_R, 350)[1]), (334, 150), ['6×Ø3.2 盲孔 深1.2 ±0.1，在 Ø101.6 圆上', '正上方一个，两边每隔 50°；右下空 110°'], 'l', 2.8)
    d.thin()
    for a0, a1, rr in ((90, 140, 30), (40, 90, 30), (240, 350, 22)):
        d.loop([arc(pol(rr, a0), pol(rr, a1), (0, 0), rr)], o); q_ = pol(rr+4.5, (a0+a1)/2); d.dtext(o[0]+q_[0], yc+q_[1]-1, '%g°' % (a1-a0), 2.6)
    d.dimh(o[0]-SLW, o[0]+SLW, yc-69, '出线槽 宽 8，深 7.3（从背面量）', yc-R_OW, yc-R_OW, out=True)
    d.img('ring_front.png', 348, 224, 56); d.img('ring_rear.png', 348, 161, 56); d.text(376, 220, '正面立体图', 3); d.text(376, 157, '背面立体图', 3)
    # B 放大
    k = 3; fb = 40; ox = 52; fy = lambda r: fb+(r-R_OP)*k; Y = fy(R_OW)
    d.poly([(ox+z*k, fy(r)) for z, r in top_pts()], True, 3); d.text(ox+30, 119, 'B 处放大  3:1（过一个磁铁孔）', 4)
    d.dimh(ox, ox+SK_END*k, Y+4, '14.8', Y, Y); d.dimh(ox, ox+LIPT*k, fb-7, '3.0 ±0.1', fy(R_OP+BEVW), fb, out=True, tx='L'); d.dimh(ox, ox+BEVD*k, fb-14, '2.2', fy(R_OP+BEVW), fb, out=True, tx='L')
    zh = LIPT-FM_WD; d.dimh(ox+zh*k, ox+LIPT*k, fy(FM_R+FM_HOLE)+5, '1.2', fy(FM_R+FM_HOLE), fy(FM_R+FM_HOLE), h=2.6)
    for r, xe, s in ((R_OP, BEVD, 'Ø78.64'), (R_OP+BEVW, 0, 'Ø83.04')): d.thin(); d.line((ox+xe*k-.8, fy(r)), (ox-9, fy(r))); d.text(ox-10, fy(r)-1, s, 3, 'r')
    for r, z, s in ((R_BW, SK_END, 'Ø107.4'), (R_OW, SK_END, 'Ø114')): d.thin(); d.line((ox+z*k+.8, fy(r)), (ox+SK_END*k+6, fy(r))); d.text(ox+SK_END*k+7, fy(r)-1, s, 3, 'l')
    d.thin(); d.line((ox+zh*k-.8, fy(FM_R)), (ox+SK_END*k+6, fy(FM_R))); d.text(ox+SK_END*k+7, fy(FM_R)-1, 'Ø101.6 孔位圆，孔 Ø3.2', 3, 'l')
    d.lead((ox+1.6, Y-2.4), (ox-12, Y+3), ['C1'], 'l'); m = (ox+BEVD*k/2, fy(R_OP+BEVW/2)); d.lead(m, (ox-14, m[1]+10), ['45°（与正面）'], 'r', 2.7)
    d.text(ox+SK_END*k-30, fy(R_OP+2.2), '压边（口部直边 0.8）', 3, 'l'); d.thin(); d.line((ox+SK_END*k-31, fy(R_OP+2.2)+1), (ox+2.6*k, fy(R_OP+.6)))
    # C 放大
    ox = 168; fy = lambda r: fb+(r+R_OW)*k
    d.poly([(ox+z*k, fy(r)) for z, r in bot_pts()], True, 3); d.text(ox+30, 119, 'C 处放大  3:1', 4); d.thick(); d.line((ox+SLZ*k, fb), (ox+SK_END*k, fb)); d.line((ox+SK_END*k, fb), (ox+SK_END*k, fy(-R_BW))); d.thin(); d.line((ox+SLZ*k, fy(-R_BW)), (ox+SK_END*k, fy(-R_BW)))
    d.dimh(ox+SLZ*k, ox+SK_END*k, fb-7, '7.3', fb, fb); d.dimh(ox, ox+SLZ*k, fb-7, '7.5', fb, None); d.text(ox+SLZ*k+14, fy(-55.3), '出线槽', 3)
    d.notes(250, 120, '技术要求', ['1. 黑胡桃或白橡实木，含水率 8–12%，整块加工，不拼板、无结疤。', '2. Ø78.64 口部直边只有 0.8 厚，不许崩边、裂纹；内口磨圆 R0.3。', '3. Ø78.64、Ø107.4、Ø101.6 孔位圆必须同心，偏差 ≤0.15。',
            '4. Ø107.4 内孔套在打印件上：先保证尺寸再薄涂，不许堆漆。', '5. 6 个 Ø3.2 孔放磁铁：孔底要平，深 1.2 ±0.1，绝不能钻穿正面。', '6. 出线槽在正下方；槽朝下时木纹为水平方向。', '7. 外露棱边倒钝 0.3；未注公差 ±0.2。以本图为准，与 STEP 不一致先联系。', '8. 先做 1 件样品，试装合格再做其余。'], 4.9, 2.9)
    d.title([[('材料', '黑胡桃或白橡实木，整块'), ('表面', '哑光木蜡油')], [('数量', '样品 1 件 / 共 2 件'), ('单位', 'mm')], [('比例', '1:1（A3，局部 3:1）'), ('日期', DATE+'  V7')], [('模型', '木圈_wood.step'), ('投影', '视图名称见各图上方')]], '角度表木圈', 'YANU-11'); d.save()

if __name__ == '__main__':
    S = ring(); print('ring', S.check(), 'volume', round(vol(S, cz(R_OW-CHF, R_OW, CHF)+cz(R_OP+BEVW, R_OP, BEVD)), 2)); write(S, 'wood_ring', f'{OUT}/木圈_wood.step')
    om, on = rp(R_OW, SLW); bm, bn = rp(R_BW, SLW); sr, sl, sr2, sl2 = on[2], on[1], bn[2], bn[1]; C = lambda r: [circle((0, 0), r)]
    dxf(f'{OUT}/木圈_wood.dxf', {'OUTER_D114': C(R_OW), 'THROUGH_D78_64': C(R_OP), 'FRONT_BEVEL_45DEG_D83_04': C(R_OP+BEVW), 'REAR_BORE_D107_4_TO_LIP_3_0': [bm+[bn]],
        'REAR_SLOT_W8_DEEP7_3': [[on, ('L', sr, sr2), rev([bn])[0], ('L', sl2, sl)]], 'REAR_HOLE_D3_2_DEEP1_2_IN_LIP': holes()},
        ['UNIT MM 1:1, VIEW FROM REAR, THICKNESS 14.8', 'DEPTHS PER LAYER NAME. SEE PDF. PDF DIMENSIONS GOVERN.'])
    sheet()
