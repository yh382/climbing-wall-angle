# 在打印件上刻 “YANU” 水印（深 0.4 mm，刻在装好以后看不见、也不贴胶的那一面）。
# 用法：blender -b --factory-startup -P watermark.py -- [预览图目录]
# 各个件的建模脚本（v6.py、v7.py、v7wood.py、sensor_box.py）重新出 STL 以后，再跑一次这个。
# 已经有水印的件会跳过（看文件尾部的标记），不会刻两遍。
import bpy, bmesh, sys, os, math
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..'))
TEXT = 'YANU'
DEPTH = 0.4                      # 刻多深（mm）
SIZES = [6.0, 5.0, 4.0, 3.2]     # 字高从大到小试，放得下就用
FONT = '/System/Library/Fonts/Supplemental/Arial Bold.ttf'
MARK = b'YANU-WATERMARK'         # 写进 STL 文件头（二进制 STL 前 80 字节），用来判断刻过没有

# (文件, 平面法向, 平面位置；None = 这个方向最外面那个平面)   坐标同 geom.py：z=0 是正面，z 越大越靠墙
PARTS = [
    ('6-V7-打印两件式/前圈_bezel.stl', '+z', 3.0),   # 前圈正面压边的里侧（背面那圈太窄放不下）
    ('6-V7-打印两件式/后座_body.stl', '+z', 7.0),    # 后座里面朝后的那层平台（装好看不见）
    ('6-V7-打印两件式/底座_base.stl', '-z', None),   # 底座朝后座那面
    ('7-V7-木框版/后座_木框用.stl', '+z', 7.0),
    ('7-V7-木框版/底座_base.stl', '-z', None),
    ('8-传感器盒/盒体_box.stl', '+x', None),          # 盒体侧面外壁（盒底要贴 VHB）
    ('8-传感器盒/盒盖_lid.stl', '+z', None),          # 盒盖外面（避开箭头）
]

def axis_vec(s):
    v = Vector((0, 0, 0)); v['xyz'.index(s[1])] = 1 if s[0] == '+' else -1; return v

def frame_for(n):
    up = Vector((0, 0, 1)) if abs(n.z) < 0.5 else Vector((0, 1, 0))
    r = up.cross(n).normalized()          # 从外面看过去：字往右写
    u = n.cross(r).normalized()
    return r, u

def make_text(size):
    cu = bpy.data.curves.new('wm', 'FONT'); cu.body = TEXT
    cu.font = bpy.data.fonts.load(FONT); cu.size = size / 0.72   # Arial 大写字高约 0.72 个字号
    cu.extrude = (DEPTH + 0.6) / 2; cu.align_x = 'CENTER'; cu.align_y = 'CENTER'
    ob = bpy.data.objects.new('wm', cu); bpy.context.collection.objects.link(ob)
    bpy.context.view_layer.objects.active = ob; ob.select_set(True)
    bpy.ops.object.convert(target='MESH')
    ob = bpy.context.view_layer.objects.active
    xs = [v.co for v in ob.data.vertices]
    lo = Vector((min(v.x for v in xs), min(v.y for v in xs))); hi = Vector((max(v.x for v in xs), max(v.y for v in xs)))
    c = (lo + hi) / 2
    for v in ob.data.vertices: v.co.x -= c.x; v.co.y -= c.y
    return ob, (hi.x - lo.x), (hi.y - lo.y)

def has_mark(path):
    with open(path, 'rb') as f: return f.read(80).startswith(MARK)

def set_mark(path):
    with open(path, 'r+b') as f:
        head = f.read(5)
        if head.lower() == b'solid': return   # ASCII STL 不写
        f.seek(0); f.write(MARK.ljust(80, b' '))

def process(rel, face, plane, preview_dir):
    path = os.path.join(ROOT, rel)
    if not os.path.exists(path): print(f'[wm] {rel}：没有这个文件，跳过'); return True
    if has_mark(path): print(f'[wm] {rel}：已经刻过，跳过'); return True
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.wm.stl_import(filepath=path)
    part = bpy.context.selected_objects[0]
    n = axis_vec(face); ax = 'xyz'.index(face[1])
    co = [v.co[ax] for v in part.data.vertices]
    if plane is None: plane = max(co) if face[0] == '+' else min(co)
    vol0 = volume(part)
    bvh = BVHTree.FromObject(part, bpy.context.evaluated_depsgraph_get())
    r, u = frame_for(n)
    # 平面上哪些点是“平的、就在这个面上”：从外面 1 mm 往里打射线，刚好打在平面上、法向朝外
    others = [i for i in range(3) if i != ax]
    lo = [min(v.co[i] for v in part.data.vertices) for i in range(3)]
    hi = [max(v.co[i] for v in part.data.vertices) for i in range(3)]
    def flat(p):
        o = p + n * 1.0
        hit, nor, _, dist = bvh.ray_cast(o, -n, 1.2)
        return hit is not None and abs(dist - 1.0) < 0.01 and nor.dot(n) > 0.999
    target = Vector((0, 0, 0)); target[ax] = plane
    for i in others: target[i] = (lo[i] + hi[i]) / 2
    for size in SIZES:
        txt, w, h = make_text(size)
        hw, hh = w / 2 + 1.0, h / 2 + 1.0   # 字周围留 1 mm 平地
        best = None
        step = 1.0
        rng = int(max(hi[i] - lo[i] for i in others) / step / 2) + 1
        cands = []
        for a in range(-rng, rng + 1):
            for b in range(-rng, rng + 1):
                c = target + r * (a * step) + u * (b * step)
                cands.append(((a * a + b * b), c))
        cands.sort(key=lambda t: t[0])
        for _, c in cands:
            ok = True
            k = 0.5
            sx = int(hw / k); sy = int(hh / k)
            for i in range(-sx, sx + 1):
                for j in range(-sy, sy + 1):
                    if not flat(c + r * (i * k) + u * (j * k)): ok = False; break
                if not ok: break
            if ok: best = c; break
        if best is None:
            bpy.data.objects.remove(txt); continue
        # 摆字：字的 x→r，y→u，z→n；厚度中心在平面外 (0.6-DEPTH)/2
        M = Matrix((r, u, n)).transposed().to_4x4()
        M.translation = best + n * ((0.6 - DEPTH) / 2)
        txt.matrix_world = M
        mod = part.modifiers.new('wm', 'BOOLEAN'); mod.operation = 'DIFFERENCE'; mod.object = txt; mod.solver = 'EXACT'
        bpy.context.view_layer.objects.active = part
        bpy.ops.object.modifier_apply(modifier='wm')
        vol1 = volume(part)
        bad = nonmanifold(part)
        txt.hide_render = True; txt.hide_viewport = True
        if preview_dir: preview(part, best, n, r, u, size, os.path.join(preview_dir, rel.replace('/', '__') + '.png'))
        bpy.ops.object.select_all(action='DESELECT'); part.select_set(True)
        bpy.ops.wm.stl_export(filepath=path, export_selected_objects=True, ascii_format=False)
        set_mark(path)
        print(f'[wm] {rel}：字高 {size} mm，刻在 {face} 面 ({best.x:.1f}, {best.y:.1f}, {best.z:.1f})，体积 {vol0:.0f} → {vol1:.0f} mm³，破面边 {bad}')
        return True
    print(f'[wm] {rel}：{face} 面上找不到放得下的平地，没刻'); return False

def volume(ob):
    bm = bmesh.new(); bm.from_mesh(ob.data); v = bm.calc_volume(); bm.free(); return abs(v)

def nonmanifold(ob):
    bm = bmesh.new(); bm.from_mesh(ob.data); k = sum(1 for e in bm.edges if not e.is_manifold); bm.free(); return k

def preview(part, c, n, r, u, size, out):
    sc = bpy.context.scene
    sc.render.engine = 'BLENDER_WORKBENCH'
    sc.display.shading.light = 'STUDIO'; sc.display.shading.show_cavity = True
    sc.render.resolution_x = sc.render.resolution_y = 600
    cam = bpy.data.cameras.new('c'); cam.type = 'ORTHO'; cam.ortho_scale = size * 6
    co = bpy.data.objects.new('c', cam); bpy.context.collection.objects.link(co)
    co.matrix_world = Matrix((r, u, n)).transposed().to_4x4(); co.matrix_world.translation = c + n * 50
    sc.camera = co
    sc.render.filepath = out
    bpy.ops.render.render(write_still=True)

args = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
pdir = args[0] if args else None
if pdir: os.makedirs(pdir, exist_ok=True)
fails = [rel for rel, face, plane in PARTS if not process(rel, face, plane, pdir)]
print('[wm] 完成' + (f'，没刻成：{fails}' if fails else ''))
