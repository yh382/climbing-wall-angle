# V7 木框版：木圈（代替打印前圈）+ 后座（去掉卡扣凸块、前沿开磁铁坑）+ 底座（和打印版同一个）。
# 木圈靠 6 对 Ø3×2 磁铁吸在后座前沿；屏、背胶、充电口、上墙都和打印版一样。
# blender -b --factory-startup -P v7wood.py -- <渲染临时目录>      （不带目录只出 STL + 检查）
import sys, os, math, shutil; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); sys.dont_write_bytecode = True
from v7 import *
OUTW = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '7-V7-木框版'))
os.makedirs(OUTW, exist_ok=True)
for name, fn in (('木圈_wood', woodring), ('后座_木框用', lambda: body(True)), ('底座_base', base)):
    clear(); o = fn(); d = o.dimensions
    print('PART', name, 'vol', round(vol(o), 1), 'size', [round(x, 2) for x in d], 'nonmanifold', manifold(o)); stl(o, f'{OUTW}/{name}.stl')

clear(); wd = woodring(); bd = body(True); bs = base(); bs.location.z = B_T; bpy.context.view_layer.update()
names = ['玻璃', 'LCD', '下舌', '排线', '电路板']+['铜柱']*4+['USB座']*2
S = screen(0); fm, pm = magnets(B_T); wm, bm = fmagnets(); rep = []; worst = 0
for n, o in (list(zip(names, S))+[('插头', x) for x in plugs()]+[('胖插头', x) for x in big_plug()]+[('线', x) for x in cable()]+[('尾套', x) for x in tails()]
             +[('框磁铁', x) for x in fm]+[('座磁铁', x) for x in pm]+[('木圈磁铁', x) for x in wm]+[('前沿磁铁', x) for x in bm]):
    for k, q in (('木圈', wd), ('后座', bd), ('底座', bs)):
        if n == '座磁铁' and k == '底座': continue
        v = ov(o, q)
        if v > .01: rep.append((n, k, round(v, 3))); worst = max(worst, v)
for a, b, na in ((bd, wd, '后座-木圈'), (bd, bs, '后座-底座')):
    v = ov(a, b)
    if v > .01: rep.append((na, round(v, 3))); worst = max(worst, v)
print('OVERLAPS', rep); print('FIT worst', round(worst, 4))
# 装反（转 50°）时：木圈露出的磁铁会顶在后座前沿上
for t in (0, 50, 180):
    for o in wm: o.rotation_euler = (0, 0, math.radians(t))
    bpy.context.view_layer.update(); print('ROT', t, round(sum(ov(o, bd) for o in wm), 3))
for o in wm: o.rotation_euler = (0, 0, 0)
print('wood_skirt', round(R_OW-R_BW, 2), 'gap_to_body', round(R_BW-B_R, 2), 'wood_in_front_of_magnet', round(LIPT-FM_WD, 2),
      'body_pocket_wall_in/out', round(FM_R-FM_HOLE-RIM_IN, 2), round(B_R-FM_R-FM_HOLE, 2))

RD = sys.argv[sys.argv.index('--')+1] if '--' in sys.argv else None
if RD:
    K = lambda: mat('p', (.06, .06, .065), .5)
    def label35():
        txt = mat('t', (1, .95, .85), emit=2); c = bpy.data.curves.new('t', 'FONT'); c.body = '35°'; c.size = 26; c.align_x = 'CENTER'; c.align_y = 'CENTER'; c.extrude = .02; c.materials.append(txt)
        t = bpy.data.objects.new('t', c); bpy.context.collection.objects.link(t); t.location = (0, 0, GZ-.05); t.rotation_euler = (0, math.pi, 0)
    clear(); scene(); setm(woodring(), W()); setm(body(True), K()); screen(0); label35(); cam((.35, .25, -1), (0, 0, 7.5), 137); go('w_front.png')
    clear(); scene(); setm(woodring(), W()); setm(body(True), K()); screen(0); magnets(B_T); cam((-.35, .3, 1), (0, 0, 8), 137); go('w_rear.png')
    clear(); scene(1700, 900); setm(woodring(), W()); fmagnets(); screen(30); b = setm(body(True), K()); b.location.z = 55
    wm, bm2 = fmagnets()
    for o in wm: bpy.data.objects.remove(o)
    for o in bm2: o.location.z += 55
    fm, pm = magnets(B_T+120)
    for o in fm: o.location.z += 55
    s = setm(base(), K()); s.location.z = B_T+120; cam((-1, .42, .75), (0, 0, 65), 340); go('w_explode.png')
    # 图纸用：木圈单独，正面、背面
    clear(); scene(); setm(woodring(), W()); cam((.55, .35, -1), (0, 0, 7.5), 130); go('ring_front.png')
    clear(); scene(); setm(woodring(), W()); cam((-.5, .35, 1), (0, 0, 7.5), 130); go('ring_rear.png')
