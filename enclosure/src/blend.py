import bpy, math, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from geom import *
OUT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')); N = 512
def clear(): bpy.ops.wm.read_factory_settings(use_empty=True)
def prism(loop, z0, z1, name='p'):
    pts = []
    for g in loop:
        pts.append(g[1])
        if g[0] == 'A':
            (cx, cy), r = g[3], g[4]; a0 = math.atan2(g[1][1]-cy, g[1][0]-cx); a1 = math.atan2(g[2][1]-cy, g[2][0]-cx)
            d = (a1-a0) % (2*math.pi) if g[5] else -((a0-a1) % (2*math.pi)); n = max(2, int(abs(d)/(2*math.pi)*N))
            pts += [(cx+r*math.cos(a0+d*i/n), cy+r*math.sin(a0+d*i/n)) for i in range(1, n)]
    m = bpy.data.meshes.new(name); k = len(pts)
    m.from_pydata([(*p, z0) for p in pts]+[(*p, z1) for p in pts], [], [list(range(k))[::-1], list(range(k, 2*k))]+[[i, (i+1) % k, k+(i+1) % k, k+i] for i in range(k)])
    o = bpy.data.objects.new(name, m); bpy.context.collection.objects.link(o); return o
def frus(c, r0, r1, z0, z1):
    o = prism(circle(c, 1), 0, 1); k = len(o.data.vertices)//2
    for i, v in enumerate(o.data.vertices):
        r, z = (r0, z0) if i < k else (r1, z1); x, y = v.co.x-c[0], v.co.y-c[1]; v.co = (c[0]+x*r, c[1]+y*r, z)
    return o
def lathe(P):   # 绕 z 轴旋转的实心刀具；P 是 (r, z) 外轮廓，首尾各自封到轴上
    m = bpy.data.meshes.new('l'); k = len(P); V = [(r*math.cos(2*math.pi*i/N), r*math.sin(2*math.pi*i/N), z) for i in range(N) for r, z in P]
    V += [(0, 0, P[0][1]), (0, 0, P[-1][1])]; a, b = len(V)-2, len(V)-1; F = []
    for i in range(N):
        j = (i+1) % N
        F += [[i*k+t, j*k+t, j*k+t+1, i*k+t+1] for t in range(k-1)]; F += [[a, j*k, i*k], [b, i*k+k-1, j*k+k-1]]
    m.from_pydata(V, [], F); m.validate(); o = bpy.data.objects.new('l', m); bpy.context.collection.objects.link(o); return o
def boo(a, b, op='DIFFERENCE'):
    md = a.modifiers.new('b', 'BOOLEAN'); md.object = b; md.operation = op; md.solver = 'EXACT'
    bpy.context.view_layer.objects.active = a; bpy.ops.object.modifier_apply(modifier='b'); bpy.data.objects.remove(b); return a
def frame():
    e = .5; f = prism(circle((0, 0), R_OUT), CH, T); boo(f, frus((0, 0), R_OUT-CH, R_OUT, 0, CH), 'UNION')
    boo(f, lathe([(R_OPEN+BEV_W*(1+e/BEV), -e), (R_OPEN, BEV), (R_OPEN, LIP+.1)]))   # 斜口+直孔一刀切，免得两个面重合留缝
    boo(f, prism(circle((0, 0), R_GL), LIP, Z_GL+.1)); cm, cn = cavity_parts(); boo(f, prism(cm+[cn], Z_GL, T+e))
    boo(f, prism([('L', (-SLOT_W, -70), (SLOT_W, -70)), ('L', (SLOT_W, -70), (SLOT_W, -40)), ('L', (SLOT_W, -40), (-SLOT_W, -40)), ('L', (-SLOT_W, -40), (-SLOT_W, -70))], SLOT_Z, T+e))
    for h in holes(): boo(f, prism(h, T-HOLE_DEPTH, T+e))
    f.name = 'frame'; return f
def plate():
    p = prism(plate_outer(), 0, P_T)
    for l in plate_cuts(): boo(p, prism(l, -.5, P_T+.5))
    p.name = 'plate'; return p
def vol(o):
    o.data.calc_loop_triangles(); s = 0; v = o.data.vertices
    for t in o.data.loop_triangles: a, b, c = (v[i].co for i in t.vertices); s += a.dot(b.cross(c))/6
    return s
def stl(o, path):
    bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.wm.stl_export(filepath=path, export_selected_objects=True)
if __name__ == '__main__':
    clear(); o = frame(); print('VOL frame', round(vol(o), 1)); stl(o, f'{OUT}/1-木框/frame_wood.stl')
    clear(); o = plate(); print('VOL plate', round(vol(o), 1)); stl(o, f'{OUT}/2-背板/back_plate.stl')
