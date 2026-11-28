# 回读 STEP：每条棱的端点都落在曲线上，每个面的所有顶点都落在曲面上，每条棱正反各用一次。
import re, sys, math
def run(path):
    t = open(path).read(); t = t[t.index('DATA;')+5:]
    E = {int(m[1]): m[2] for m in re.finditer(r'#(\d+)=(.*?);\n', t)}
    R = lambda s: [int(x) for x in re.findall(r'#(\d+)', s)]
    for k, v in E.items():
        for r in R(v): assert r in E, (k, r)
    xyz = lambda k: [float(x) for x in re.search(r'\(([^()]*)\)\)?$', E[k])[1].split(',')]
    sub = lambda a, b: [x-y for x, y in zip(a, b)]; dot = lambda a, b: sum(x*y for x, y in zip(a, b)); nm = lambda a: math.sqrt(dot(a, a))
    worst = 0; use = {}; nf = 0
    def ep(e): return [xyz(R(E[v])[0]) for v in R(E[e])[:2]]
    for k, v in E.items():
        if v.startswith('EDGE_CURVE'):
            c = R(v)[2]; a, b = ep(k)
            if E[c].startswith('CIRCLE'):
                o = xyz(R(E[R(E[c])[0]])[0]); r = float(E[c].rsplit(',', 1)[1][:-1])
                worst = max(worst, abs(nm(sub(a, o))-r), abs(nm(sub(b, o))-r), abs(a[2]-o[2]))
        if v.startswith('ADVANCED_FACE'):
            nf += 1; rr = R(v); sf = rr[-1]; s = E[sf]; pl = R(E[R(s)[0]]); o = xyz(pl[0]); z = xyz(pl[1]); pts = []
            for bd in rr[:-1]:
                for oe in R(E[R(E[bd])[0]]):
                    e = R(E[oe])[0]; use.setdefault(e, []).append(E[oe][-3]); pts += ep(e)
            for p in pts:
                d = sub(p, o); h = dot(d, z); rad = nm([x-h*y for x, y in zip(d, z)])
                if s.startswith('PLANE'): err = abs(h)
                elif s.startswith('CYL'): err = abs(rad-float(s.rsplit(',', 1)[1][:-1]))
                else:
                    r0, al = [float(x) for x in s[:-1].split(',')[-2:]]; err = abs(rad-(r0+h*math.tan(al)))
                worst = max(worst, err)
    assert all(sorted(u) == ['F', 'T'] for u in use.values()), 'open shell'
    print(path.split('/')[-1], 'faces', nf, 'edges', len(use), 'max geometric error mm %.1e' % worst)
for p in sys.argv[1:]: run(p)
