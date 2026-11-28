import bpy, sys, os, math
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from blend import *
from mathutils import Vector, Matrix
RD = sys.argv[sys.argv.index('--')+1] if '--' in sys.argv else '.'
def mat(n, c, rough=.6, metal=0, emit=None):
    m = bpy.data.materials.new(n); m.use_nodes = True; b = m.node_tree.nodes['Principled BSDF']
    b.inputs['Base Color'].default_value = (*c, 1); b.inputs['Roughness'].default_value = rough; b.inputs['Metallic'].default_value = metal
    if emit: b.inputs['Emission Color'].default_value = (*c, 1); b.inputs['Emission Strength'].default_value = emit
    return m
def setm(o, m): o.data.materials.clear(); o.data.materials.append(m); return o
def scene(w=900, h=900):
    sc = bpy.context.scene; sc.render.engine = 'CYCLES'; sc.cycles.samples = 48; sc.cycles.use_denoising = True; sc.cycles.device = 'CPU'
    sc.render.resolution_x, sc.render.resolution_y = w, h; sc.view_settings.view_transform = 'Standard'
    W = bpy.data.worlds.new('w'); sc.world = W; W.use_nodes = True; W.node_tree.nodes['Background'].inputs[0].default_value = (1, 1, 1, 1); W.node_tree.nodes['Background'].inputs[1].default_value = .55
    sc.render.film_transparent = True
    bpy.context.view_layer.update()
def sun(d, e):
    l = bpy.data.lights.new('s', 'SUN'); l.energy = e; l.angle = .2; o = bpy.data.objects.new('s', l); bpy.context.collection.objects.link(o)
    o.rotation_euler = Vector(d).to_track_quat('-Z', 'Y').to_euler()
def cam(direction, target, scale):
    c = bpy.data.cameras.new('c'); c.type = 'ORTHO'; c.ortho_scale = scale; c.clip_end = 5000; o = bpy.data.objects.new('c', c); bpy.context.collection.objects.link(o)
    d = Vector(direction).normalized(); z = d; up = Vector((0, 1, 0)); x = up.cross(z).normalized(); y = z.cross(x)
    R = Matrix((x, y, z)).transposed().to_4x4(); R.translation = Vector(target)+d*600; o.matrix_world = R; bpy.context.scene.camera = o
    sun(-(d+x*.6+y*.9), 2.6); sun(-(d-x*1.2+y*.1), .7)
def go(p): bpy.context.scene.render.filepath = f'{RD}/{p}'; bpy.ops.render.render(write_still=True)
WOOD = ((.20, .085, .035), .55, 0)
def rect(x0, x1, y0, y1): return [('L', (x0, y0), (x1, y0)), ('L', (x1, y0), (x1, y1)), ('L', (x1, y1), (x0, y1)), ('L', (x0, y1), (x0, y0))]
def polyg(P): return [('L', a, b) for a, b in zip(P, P[1:]+P[:1])]
def radial(s, d0, d1, w):
    u = (s*.70711, -.70711); v = (-u[1], u[0]); return polyg([(u[0]*d+v[0]*k, u[1]*d+v[1]*k) for d, k in [(d0, -w), (d1, -w), (d1, w), (d0, w)]])
def screen(dz):  # 简化的屏，尺寸按微雪 2024-12-26 图；玻璃正面在 GLASS_Z+dz
    o = GLASS_Z+dz; L = []
    L.append(setm(prism(circle((0, 0), 47.93), o, o+.7), mat('gl', (.004, .004, .005), .12)))
    L.append(setm(prism(circle((0, 0), 36.5), o+.7, o+3.66), mat('lcd', (.55, .55, .56), .4, .6)))
    L.append(setm(prism(rect(-20.4, 20.4, -39.2, -30), o+1.4, o+3.6), mat('tg', (.5, .5, .5), .4, .6)))
    L.append(setm(prism(rect(-14.95, 14.95, -44.53, -15), o+1.5, o+6.2), mat('fpc', (.01, .01, .01), .6)))
    P = [(-33, 18), (-33, -14), (-24, -27), (-18, -30), (18, -30), (24, -27), (33, -14), (33, 18), (14, 35.5), (-14, 35.5)]
    L.append(setm(prism(polyg(P), o+4.11, o+5.71), mat('pcb', (.01, .08, .25), .5)))
    br = mat('br', (.7, .5, .15), .35, .9); st = mat('st', (.6, .6, .6), .3, .9)
    for c in M2: L.append(setm(prism(circle(c, 2), o+5.71, o+STANDOFF), br))
    for s in (1, -1): L.append(setm(prism(radial(s, 28, 35.4, 4.5), o+5.71, o+8.96), st))
    return L
def spacers(dz): return [setm(prism(circle(c, 2), dz+GLASS_Z+STANDOFF, dz+GLASS_Z+STANDOFF+SPACER), mat('ny', (.8, .8, .78), .6)) for c in M2]
def screws(dz, gap=0.):   # 木框上的 4 颗螺丝；头底面离背板 gap
    L = []; m = mat('sc', (.55, .55, .55), .3, .9)
    for a in HOLE_ANG:
        c = pol(PCD_R, a); L.append(setm(prism(circle(c, 1.45), dz+T-7, dz+T+P_T+gap), m)); L.append(setm(prism(circle(c, 3.5), dz+T+P_T+gap, dz+T+P_T+gap+2), m))
    return L
def plugs(): return [prism(radial(s, 35.4, 48.4, 6), GLASS_Z+5.71+1.6-3.25, GLASS_Z+5.71+1.6+3.25) for s in (1, -1)]
def tails(w=7., L=15.):   # UART 口（背面看右下）弯头的尾套，朝下和朝上各一
    u = (.70711, -.70711); out = []
    for s in (1, -1):
        v = (-u[1]*s, u[0]*s); out.append(prism(polyg([(u[0]*d+v[0]*k, u[1]*d+v[1]*k) for d, k in [(44.4-w/2, 0), (44.4+w/2, 0), (44.4+w/2, L), (44.4-w/2, L)]][::s]), GLASS_Z+5.71+1.6-3.25, GLASS_Z+5.71+1.6+3.25))
    return out
def label(txt, size, z, y, m):
    c = bpy.data.curves.new('t', 'FONT'); c.body = txt; c.size = size; c.align_x = 'CENTER'; c.align_y = 'CENTER'; c.extrude = .02
    o = bpy.data.objects.new('t', c); bpy.context.collection.objects.link(o); o.location = (0, y, z); o.rotation_euler = (0, math.pi, 0); c.materials.append(m)
def W(): return mat('f', *WOOD)
if __name__ == '__main__':
    F, B = (.55, .35, -1), (-.5, .35, 1); K = lambda: mat('p', (.03, .03, .03), .5)
    clear(); scene(); setm(frame(), W()); cam(F, (0, 0, 7.5), 128); go('front.png')
    clear(); scene(); setm(frame(), W()); cam(B, (0, 0, 7.5), 128); go('rear.png')
    clear(); scene(); setm(frame(), W()); screen(0); label('35°', 26, GLASS_Z-.05, 0, mat('t', (1, .95, .85), emit=2)); cam((.35, .25, -1), (0, 0, 7.5), 135); go('asm.png')
    clear(); scene(); setm(plate(), K()); cam(B, (0, 0, 1.5), 128); go('plate.png')
    clear(); scene(1700, 900); setm(frame(), W()); screen(55); spacers(80); p = setm(plate(), K()); p.location.z = 120; cam((-1, .42, .75), (0, 0, 66), 325); go('explode.png')
    for nm, t in (('lock0', TURN), ('lock1', 0)):      # 背面看：放进去 / 转到位
        clear(); scene(); setm(frame(), W()); p = setm(plate(), mat('p', (.12, .12, .125), .5)); p.location.z = T; p.rotation_euler = (0, 0, math.radians(t)); screws(0, .3); cam((-.05, .12, 1), (0, 0, 9), 128); go(nm+'.png')
