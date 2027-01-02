"""Turns a prop model into a small text file the game builds its own mesh from: Content/Data/models/<name>.txt.
blender -b --factory-startup -P Tools/make_props.py -- <folder of GLB files> <output folder>
Each line is one triangle: nine whole centimetres, then a colour. The first line is the colour the rest are measured against."""
import bpy, sys, os, glob
import numpy as np
SRC, OUT = sys.argv[-2:]
# name: triangles to keep, size in cm (length, width, height; 0 keeps the shape), colour it should average, how much of its own colour stays
PROPS = {
    'tree_pine':    (190, (0, 0, 800), (.075, .125, .06), 1),
    'tree_dead':    (230, (0, 0, 680), (.17, .125, .095), 0),
    'bush':         (130, (0, 0, 120), (.125, .165, .06), 0),
    'boulder':      (130, (200, 0, 0), (.24, .225, .21), .5),
    'streetlight':  (200, (0, 0, 700), (.11, .115, .12), .6),
    'water_tower':  (900, (0, 0, 1400), (.21, .10, .065), .8),
    'crate':        (140, (0, 0, 0), (.34, .24, .12), .6),
    'sandbag_wall': (300, (210, 66, 100), (.36, .29, .18), .6),
}
lin = lambda c: np.where(c <= .04045, c / 12.92, ((c + .055) / 1.055) ** 2.4)
for name, (keep, size, mean, own) in PROPS.items():
    f = glob.glob(os.path.join(SRC, name + '_*.glb'))[0]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=f)
    o = next(x for x in bpy.data.objects if x.type == 'MESH')
    bpy.context.view_layer.objects.active = o; o.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.mesh.remove_doubles(threshold=.002); bpy.ops.mesh.normals_make_consistent(inside=False); bpy.ops.object.mode_set(mode='OBJECT')
    n0 = len(o.data.polygons)
    if n0 > keep:
        m = o.modifiers.new('d', 'DECIMATE'); m.ratio = keep / n0; bpy.ops.object.modifier_apply(modifier='d')
    me = o.data; me.calc_loop_triangles()
    V = np.array([(o.matrix_world @ v.co)[:] for v in me.vertices]) * 100
    V[:, :2] -= (V.max(0) + V.min(0))[:2] / 2; V[:, 2] -= V[:, 2].min()
    span = np.ptp(V, axis=0); k = [s / d if s else 0 for s, d in zip(size, span)]; one = max(k) or 1
    V *= [x or one for x in k]; V[:, 1] *= -1  # the game's Y runs the other way
    if name in ('tree_pine', 'tree_dead', 'streetlight'):
        foot = V[V[:, 2] < V[:, 2].max() * .06]; V[:, :2] -= (foot.max(0) + foot.min(0))[:2] / 2  # stand it on its own foot
    if name == 'streetlight':  # the arm points along X
        d = V[V[:, 2] > 560].mean(0); a = -np.arctan2(d[1], d[0]); V[:, :2] = V[:, :2] @ np.array([[np.cos(a), np.sin(a)], [-np.sin(a), np.cos(a)]])
    img = next((i for i in bpy.data.images if i.size[0]), None); w, h = img.size; px = np.array(img.pixels[:]).reshape(h, w, 4)[:, :, :3]
    uv = me.uv_layers.active.data
    T = [t for t in me.loop_triangles]
    C = []
    for t in T:
        u = np.mean([uv[l].uv[:] for l in t.loops], axis=0); C.append(lin(px[int(u[1] * h) % h, int(u[0] * w) % w]))
    C = np.array(C); area = np.array([t.area for t in T])[:, None]
    avg = (C * area).sum(0) / area.sum()
    shade = np.clip(C / np.maximum(avg, .004), .15, 3) if name == 'tree_pine' else np.clip(C.mean(1, keepdims=True) / max(avg.mean(), .004), .3, 2.2).repeat(3, 1)
    if name == 'tree_pine': brown = C[:, 0] > C[:, 1]; shade[brown] = np.array([.13, .085, .05]) / mean; shade[~brown] = 1
    col = np.array(mean) * (1 + (shade - 1) * own)
    top = col.max(0)
    with open(os.path.join(OUT, name + '.txt'), 'w', newline='\n') as out:
        out.write('%.4f %.4f %.4f\n' % tuple(top))
        for t, c in zip(T, col):
            p = [V[i] for i in t.vertices]  # turning Y over also turns the corners the way the game wants them
            out.write(' '.join('%d' % round(x) for q in p for x in q) + ' %.3f %.3f %.3f\n' % tuple(c / top))
    print('PROP', name, 'from', n0, 'to', len(T), 'triangles, cm', np.round(np.ptp(V, axis=0)), 'colours', len({tuple(np.round(c, 2)) for c in col}))
