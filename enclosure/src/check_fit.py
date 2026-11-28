# 干涉检查：屏、插头、垫柱、螺丝头与木框/背板的重叠体积都应为 0；卡入过程每 2° 查一次。
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); sys.dont_write_bytecode = True
from render import *
def ov(A, B):
    def cp(o): n = o.copy(); n.data = o.data.copy(); bpy.context.collection.objects.link(n); bpy.context.view_layer.update(); return n
    a, b = cp(A), cp(B); boo(a, b, 'INTERSECT'); v = abs(vol(a)) if len(a.data.polygons) else 0; bpy.data.objects.remove(a); return v
clear(); f = frame(); p = plate(); p.location.z = T; bpy.context.view_layer.update()
names = ['玻璃', 'LCD', '下舌', '排线', '电路板']+['铜柱']*4+['USB座']*2
S = screen(0); P = plugs(); H = screws(0, .05); worst = 0
for n, o in list(zip(names, S))+[('插头', x) for x in P]+[('垫柱', x) for x in spacers(0)]:
    for k, q in (('木框', f), ('背板', p)):
        v = ov(o, q)
        if v > .01: print('OVERLAP', n, k, round(v, 3)); worst = max(worst, v)
for t in range(0, int(TURN)+1, 2):   # 背板从 +12° 转回 0°
    p.rotation_euler = (0, 0, math.radians(t)); bpy.context.view_layer.update(); v = sum(ov(h, p) for h in H)
    shaft = sum(ov(h, p) for h in H[::2]); head = sum(ov(h, p) for h in H[1::2]); print('turn', t, 'shaft', round(shaft, 4), 'head', round(head, 4)); worst = max(worst, shaft)
# UART 口插头和尾套（宽 7、长 15）跟着屏从 +12° 转到 0°，与木框、背板、电路板的干涉
M = [plugs()[0]]+tails()
for t in range(0, int(TURN)+1, 2):
    for n, o in zip(('插头', '尾套上', '尾套下'), M):
        o.rotation_euler = (0, 0, math.radians(t)); bpy.context.view_layer.update(); v = ov(o, f); worst = max(worst, v); print('turn plug', t, n, round(v, 4))
p.rotation_euler = (0, 0, 0); bpy.context.view_layer.update()
for o in M[1:]:
    o.rotation_euler = (0, 0, 0); bpy.context.view_layer.update()
    for n, q in [('背板', p)]+list(zip(names, S))[1:]:
        v = ov(o, q)
        if v > .01: print('OVERLAP 尾套', n, round(v, 3)); worst = max(worst, v)
# 转 12° 时螺丝头应能从进口穿过；转到 0° 时应被挡住
for t, want in ((TURN, 0), (0, 1)):
    p.rotation_euler = (0, 0, math.radians(t)); p.location.z = T+P_T; bpy.context.view_layer.update(); v = sum(ov(h, p) for h in H[1::2]); print('head through plate at', t, round(v, 2), 'OK' if (v > 1) == bool(want) else 'BAD')
print('FIT worst', worst)
