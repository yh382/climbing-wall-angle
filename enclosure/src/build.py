import math, os
from geom import *
from step import *
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
def split_v(S, p, z0, zm, z1):
    """把竖棱 p:z0-z1 在 zm 处断成两段，两侧面一致。"""
    k = lambda z: tuple(round(v, 7)+0.0 for v in (*p, z))
    old = ('L', k(z0), k(z1)); A = ('L', k(z0), k(zm)); B = ('L', k(zm), k(z1))
    for _, _, loops in S.faces:
        for l in loops:
            for i, (key, d) in enumerate(list(l)):
                if key == old:
                    l[i:i+1] = [(A, True), (B, True)] if d else [(B, False), (A, False)]; break
    S.use = {}
    for _, _, loops in S.faces:
        for l in loops:
            for key, d in l: S.use.setdefault(key, []).append(d)
def frame():
    O = (0, 0); S = Solid(); C = lambda r: circle(O, r); oc = C(R_OUT); cir = C(R_OUT-CH); face = C(R_OPEN+BEV_W); op = C(R_OPEN); gl = C(R_GL)
    flat(S, 0., False, [cir, rev(face)])
    for g0, g1 in zip(cir, oc): cone(S, g0, 0., g1, CH)
    for g0, g1 in zip(rev(face), rev(op)): cone(S, g0, 0., g1, BEV)
    for g in rev(op): wall(S, g, BEV, LIP)
    flat(S, LIP, True, [gl, rev(op)])
    for g in rev(gl): wall(S, g, LIP, Z_GL)
    om, on = ring_parts(R_OUT); sr, sl = on[2], on[1]; e, w = (R_OUT, 0.), (-R_OUT, 0.)
    wall(S, oc[0], CH, T)                          # 上半圆柱；下半圆柱在出线槽处断开
    S.face(('CYL', (0, 0, CH), R_OUT), True, [[to3([oc[1]], CH)[0], ('L', (*e, CH), (*e, T)), r3(to3([om[0]], T))[0], ('L', (*sr, T), (*sr, SLOT_Z)),
            r3(to3([on], SLOT_Z))[0], ('L', (*sl, SLOT_Z), (*sl, T)), r3(to3([om[2]], T))[0], ('L', (*w, T), (*w, CH))]])
    cm, cn = cavity_parts(); sr2, sl2 = cn[2], cn[1]
    flat(S, Z_GL, True, [cm+[cn], rev(gl)])
    for g in rev(cm): wall(S, g, Z_GL, T)
    wall(S, rev([cn])[0], Z_GL, SLOT_Z); split_v(S, sr2, Z_GL, SLOT_Z, T); split_v(S, sl2, Z_GL, SLOT_Z, T)
    flat(S, SLOT_Z, True, [[on, ('L', sr, sr2), rev([cn])[0], ('L', sl2, sl)]])
    wall(S, ('L', sr2, sr), SLOT_Z, T); wall(S, ('L', sl, sl2), SLOT_Z, T)
    flat(S, T, True, [om+[('L', sl, sl2)]+rev(cm)+[('L', sr2, sr)]]+[rev(h) for h in holes()])
    for h in holes():
        for g in rev(h): wall(S, g, T-HOLE_DEPTH, T)
        flat(S, T-HOLE_DEPTH, True, [h])
    return S
def plate():
    S = Solid(); out = plate_outer(); th = plate_cuts()
    for z, up in ((0., False), (P_T, True)): flat(S, z, up, [out]+[rev(h) for h in th])
    for l in [out]+[rev(h) for h in th]:
        for g in l: wall(S, g, 0., P_T)
    return S
def vol(S, cones): return sum(z*s*A for z, s, A in S.horiz)+cones   # 散度定理
def cz(r0, r1, h, n=4000): return -2*math.pi*sum((i+.5)/n*h*(r0+(r1-r0)*(i+.5)/n)*abs(r1-r0)/n for i in range(n))
if __name__ == '__main__':
    S = frame(); print('frame', S.check(), 'volume', round(vol(S, cz(R_OUT-CH, R_OUT, CH)+cz(R_OPEN+BEV_W, R_OPEN, BEV)), 2)); write(S, 'frame_wood', f'{OUT}/1-木框/frame_wood.step')
    S = plate(); print('plate', S.check(), 'volume', round(vol(S, 0), 2)); write(S, 'back_plate', f'{OUT}/2-背板/back_plate.step')
