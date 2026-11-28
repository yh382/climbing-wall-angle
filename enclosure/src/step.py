# 直接写 AP214 STEP（边界表示）。每条棱必须被两个面以相反方向各用一次，否则报错。
import math, datetime
class Solid:
    def __init__(s): s.faces = []; s.use = {}; s.horiz = []
    def edge(s, e):
        """e: ('L',P,Q) 或 ('A',P,Q,C,r,ccw) 三维点；返回 (规范键, 同向?)"""
        k = lambda p: tuple(round(v, 7)+0.0 for v in p)
        if e[0] == 'L':
            a, b = k(e[1]), k(e[2]); f = a < b
            key = ('L', a, b) if f else ('L', b, a)
        else:
            a, b = k(e[1]), k(e[2]); f = e[5]
            key = ('A', a, b, k(e[3]), round(e[4], 7)) if f else ('A', b, a, k(e[3]), round(e[4], 7))
        s.use.setdefault(key, []).append(f); return key, f
    def face(s, surf, sense, loops):
        for l in loops:
            for x, y in zip(l, l[1:]+l[:1]):
                assert max(abs(p-q) for p, q in zip(x[2], y[1])) < 1e-6, ('loop open', x, y)
        s.faces.append((surf, sense, [[s.edge(e) for e in l] for l in loops]))
    def check(s):
        for k, v in s.use.items(): assert sorted(v) == [False, True], (k, v)
        V = {p for k in s.use for p in k[1:3]}; E = len(s.use); F = len(s.faces); L = sum(len(f[2]) for f in s.faces)
        return dict(V=len(V), E=E, F=F, euler=len(V)-E+F-(L-F))   # 2(1-亏格)
def to3(loop, z):
    return [('L', (*g[1], z), (*g[2], z)) if g[0] == 'L' else ('A', (*g[1], z), (*g[2], z), (*g[3], z), g[4], g[5]) for g in loop]
def r3(loop):
    return [('L', e[2], e[1]) if e[0] == 'L' else ('A', e[2], e[1], e[3], e[4], not e[5]) for e in reversed(loop)]
def flat(S, z, up, loops):
    """loops: 2D，外圈逆时针、内圈顺时针（按从 +z 看）"""
    from geom import area
    L = [to3(l, z) for l in loops]
    if not up: L = [r3(l) for l in L]
    S.face(('PLANE', (0, 0, z), (0, 0, 1 if up else -1), (1, 0, 0)), True, L)
    S.horiz.append((z, 1 if up else -1, sum(area(l) for l in loops)))
def wall(S, g, z0, z1):
    """沿 2D 段 g 的竖直壁，实体在 g 前进方向的左侧，法线朝右。"""
    p, q = g[1], g[2]
    lo = to3([g], z0)[0]; hi = r3(to3([g], z1))[0]
    loop = [lo, ('L', (*q, z0), (*q, z1)), hi, ('L', (*p, z1), (*p, z0))]
    if g[0] == 'L':
        dx, dy = q[0]-p[0], q[1]-p[1]; n = math.hypot(dx, dy)
        S.face(('PLANE', (*p, z0), (dy/n, -dx/n, 0), (0, 0, 1)), True, [loop])
    else: S.face(('CYL', (*g[3], z0), g[4]), g[5], [loop])
def cone(S, g0, z0, g1, z1):
    """圆台面：g0 在 z0，g1 在 z1，同圆心同角度；实体在内侧(逆时针)或外侧(顺时针)。"""
    lo = to3([g0], z0)[0]; hi = r3(to3([g1], z1))[0]
    loop = [lo, ('L', (*g0[2], z0), (*g1[2], z1)), hi, ('L', (*g1[1], z1), (*g0[1], z0))]
    up = g1[4] > g0[4]
    S.face(('CONE', (*g0[3], z0), g0[4], math.atan(abs(g1[4]-g0[4])/(z1-z0)), up), g0[5], [loop])
def write(S, name, path):
    out = []; n = [0]
    def w(t): n[0] += 1; out.append(f'#{n[0]}={t};'); return f'#{n[0]}'
    f = lambda v: ('%.9f' % (v+0.0)).rstrip('0') if v else '0.'
    tup = lambda p: '('+','.join(f(v) for v in p)+')'
    cp = {}
    def pt(p):
        if p not in cp: cp[p] = w(f"CARTESIAN_POINT('',{tup(p)})")
        return cp[p]
    dr = {}
    def di(p):
        p = tuple(round(v, 12)+0.0 for v in p)
        if p not in dr: dr[p] = w(f"DIRECTION('',{tup(p)})")
        return dr[p]
    def ax(o, z, x): return w(f"AXIS2_PLACEMENT_3D('',{pt(tuple(o))},{di(z)},{di(x)})")
    ac = w("APPLICATION_CONTEXT('automotive design')")
    w(f"APPLICATION_PROTOCOL_DEFINITION('international standard','automotive_design',2000,{ac})")
    pc = w(f"PRODUCT_CONTEXT('',{ac},'mechanical')"); pdc = w(f"PRODUCT_DEFINITION_CONTEXT('part definition',{ac},'design')")
    pr = w(f"PRODUCT('{name}','{name}','',({pc}))"); w(f"PRODUCT_RELATED_PRODUCT_CATEGORY('part',$,({pr}))")
    pf = w(f"PRODUCT_DEFINITION_FORMATION('','',{pr})"); pd = w(f"PRODUCT_DEFINITION('design','',{pf},{pdc})")
    pds = w(f"PRODUCT_DEFINITION_SHAPE('','',{pd})")
    mm = w("(LENGTH_UNIT()NAMED_UNIT(*)SI_UNIT(.MILLI.,.METRE.))"); ra = w("(NAMED_UNIT(*)PLANE_ANGLE_UNIT()SI_UNIT($,.RADIAN.))"); sr = w("(NAMED_UNIT(*)SI_UNIT($,.STERADIAN.)SOLID_ANGLE_UNIT())")
    un = w(f"UNCERTAINTY_MEASURE_WITH_UNIT(LENGTH_MEASURE(1.E-05),{mm},'distance_accuracy_value','')")
    ctx = w(f"(GEOMETRIC_REPRESENTATION_CONTEXT(3)GLOBAL_UNCERTAINTY_ASSIGNED_CONTEXT(({un}))GLOBAL_UNIT_ASSIGNED_CONTEXT(({mm},{ra},{sr}))REPRESENTATION_CONTEXT('',''))")
    vt = {}; ed = {}
    def vx(p):
        if p not in vt: vt[p] = w(f"VERTEX_POINT('',{pt(p)})")
        return vt[p]
    def ec(k):
        if k in ed: return ed[k]
        a, b = vx(k[1]), vx(k[2])
        if k[0] == 'L':
            d = [q-p for p, q in zip(k[1], k[2])]; L = math.sqrt(sum(v*v for v in d))
            v = w(f"VECTOR('',{di([x/L for x in d])},1.)"); c = w(f"LINE('',{pt(k[1])},{v})")
        else:
            c = w(f"CIRCLE('',{ax(k[3], (0,0,1), (1,0,0))},{f(k[4])})")
        ed[k] = w(f"EDGE_CURVE('',{a},{b},{c},.T.)"); return ed[k]
    fs = []
    for surf, sense, loops in S.faces:
        bs = []
        for i, l in enumerate(loops):
            oe = [w(f"ORIENTED_EDGE('',*,*,{ec(k)},.{'T' if d else 'F'}.)") for k, d in l]
            el = w(f"EDGE_LOOP('',({','.join(oe)}))")
            bs.append(w(f"{'FACE_OUTER_BOUND' if i == 0 else 'FACE_BOUND'}('',{el},.T.)"))
        if surf[0] == 'PLANE': sf = w(f"PLANE('',{ax(surf[1], surf[2], surf[3])})")
        elif surf[0] == 'CYL': sf = w(f"CYLINDRICAL_SURFACE('',{ax(surf[1], (0,0,1), (1,0,0))},{f(surf[2])})")
        else:
            z = (0, 0, 1 if surf[4] else -1)
            sf = w(f"CONICAL_SURFACE('',{ax(surf[1], z, (1,0,0))},{f(surf[2])},{f(surf[3])})")
        fs.append(w(f"ADVANCED_FACE('',({','.join(bs)}),{sf},.{'T' if sense else 'F'}.)"))
    sh = w(f"CLOSED_SHELL('',({','.join(fs)}))"); so = w(f"MANIFOLD_SOLID_BREP('{name}',{sh})")
    o = ax((0., 0., 0.), (0, 0, 1), (1, 0, 0))
    rp = w(f"ADVANCED_BREP_SHAPE_REPRESENTATION('{name}',({o},{so}),{ctx})"); w(f"SHAPE_DEFINITION_REPRESENTATION({pds},{rp})")
    h = "ISO-10303-21;\nHEADER;\nFILE_DESCRIPTION(('%s'),'2;1');\nFILE_NAME('%s.step','%s',(''),(''),'','','');\nFILE_SCHEMA(('AUTOMOTIVE_DESIGN { 1 0 10303 214 1 1 1 1 }'));\nENDSEC;\nDATA;\n" % (name, name, datetime.datetime.now().isoformat(timespec='seconds'))
    open(path, 'w').write(h+'\n'.join(out)+'\nENDSEC;\nEND-ISO-10303-21;\n')
