"""Gives a rigged character (Unreal bone names, any rest pose) its movement clips.
blender -b --factory-startup -P Tools/make_clips.py -- <folder of FBX files> <output folder>
Writes <name>.fbx (mesh) and <name>_<clip>.fbx for each clip."""
import bpy, sys, os, math
from mathutils import Matrix, Vector, Quaternion
SRC, OUT = sys.argv[-2:]
FPS = 30
S = lambda t, p=0.0: math.sin(2 * math.pi * (t + p))
X, Y, Z = Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1))
def R(ax, d): return Quaternion(ax, math.radians(d))

# Rotations are about the character's own axes: X to its left, -Y forwards, Z up. t runs 0 to 1 over the clip.
# 'down' lowers the arm from wherever the rest pose has it, so T-pose and A-pose both work.
def run(t):
    p = {'spine_02': R(X, 11) @ R(Z, 7 * S(t)), 'neck_01': R(X, -6)}
    for s, k in (('l', 0), ('r', .5)):
        side = 1 if s == 'l' else -1
        w = S(t, k)
        p['thigh_' + s] = R(X, -12 - 42 * w)
        p['calf_' + s] = R(X, 34 + 44 * max(0, S(t, k - .22 + .5)) + 12 * w)
        p['foot_' + s] = R(X, 8 + 12 * -w)
        p['upperarm_' + s] = (('down', 76), R(X, 40 * w))
        p['lowerarm_' + s] = R(Z, -side * 86)
    return p, -.02 + .045 * abs(S(t, .1)) * 1
def cower(t):
    b = S(t); sh = S(t * 7)
    p = {'spine_01': R(X, 16), 'spine_03': R(X, 20 + 2 * b), 'neck_01': R(X, 14), 'head': R(X, 10 + 1.5 * b) @ R(Z, 14 * S(t, .3))}
    for s in 'lr':
        side = 1 if s == 'l' else -1
        p['thigh_' + s] = R(X, -74); p['calf_' + s] = R(X, 112); p['foot_' + s] = R(X, -38)
        p['upperarm_' + s] = (('down', 52), R(X, -62 + sh))
        p['lowerarm_' + s] = R(Z, -side * 128)
    return p, -.33
def walk(t):
    p = {'spine_01': R(X, 3), 'spine_02': R(Z, 5 * S(t)), 'head': R(X, 2) @ R(Z, 5 * S(t, .25) * .6)}
    for s, k in (('l', 0), ('r', .5)):
        side = 1 if s == 'l' else -1
        w = S(t, k)
        p['thigh_' + s] = R(X, -4 - 24 * w); p['calf_' + s] = R(X, 8 + 32 * max(0, S(t, k + .28))); p['foot_' + s] = R(X, 2 - 10 * w)
        p['upperarm_' + s] = (('down', 78), R(X, 22 * w)); p['lowerarm_' + s] = R(Z, -side * 16)
    return p, -.012 + .018 * abs(S(t, .25))
def hobble(t):
    w = S(t)
    p = {'spine_01': R(X, 15) @ R(Y, 3 * w), 'spine_03': R(X, 14), 'neck_01': R(X, -10), 'head': R(X, -10)}
    for s, k, far in (('l', 0, 15), ('r', .5, 11)):
        side = 1 if s == 'l' else -1
        v = S(t, k)
        p['thigh_' + s] = R(X, -13 - far * v); p['calf_' + s] = R(X, 20 + 13 * max(0, S(t, k + .28))); p['foot_' + s] = R(X, -6 - 3 * v)
        p['upperarm_' + s] = (('down', 74), R(X, -12 + 9 * v)); p['lowerarm_' + s] = R(Z, -side * 48)
    return p, -.03 + .01 * abs(S(t, .25))
# Where the hands go, in metres from the top of the spine of a 1.8 m figure: the rifle hand, then the one under the barrel.
# The game draws the rifle from one hand to the other.
def rifle(t):
    p, lift = run(t)
    for s in 'lr': del p['upperarm_' + s], p['lowerarm_' + s]
    b = .02 * S(2 * t)
    p['hands'] = {'r': Vector((-.17, -.24, -.30 + b)), 'l': Vector((.14, -.38, -.12 + b))}
    return p, lift
def aim(t):
    b = S(t)
    p = {'spine_01': R(X, 5), 'spine_02': R(Z, -14), 'spine_03': R(X, 4 + .8 * b), 'neck_01': R(Z, 10) @ R(X, 2), 'head': R(Y, 7) @ R(X, 3)}
    for s, f in (('l', -24), ('r', 20)): p['thigh_' + s] = R(X, f); p['calf_' + s] = R(X, 18); p['foot_' + s] = R(X, -f - 18)
    p['hands'] = {'r': Vector((-.13, -.27, -.02 + .004 * b)), 'l': Vector((-.06, -.60, .0 + .005 * b))}
    return p, -.045
# The dead. They lean, drag a leg and reach for what they are after. 'pelvis' turns the whole body.
def shamble(t):
    w = S(t)
    p = {'spine_01': R(X, 10) @ R(Y, 5 * w), 'spine_03': R(X, 10) @ R(Z, 8 * w), 'neck_01': R(X, -4) @ R(Y, 12), 'head': R(Y, 10 + 5 * S(t, .2)) @ R(X, -6)}
    for s, k, far, bend in (('l', 0, 25, 14), ('r', .5, 15, 5)):  # the right leg drags
        v = S(t, k)
        p['thigh_' + s] = R(X, -5 - far * v); p['calf_' + s] = R(X, 12 + bend * (1 + S(t, k + .28))); p['foot_' + s] = R(X, -4 - 8 * S(t, k + .25))
    p['upperarm_l'] = (('down', 66), R(X, -58 + 7 * S(t, .1))); p['lowerarm_l'] = R(X, -18 + 6 * S(t, .3))
    p['upperarm_r'] = (('down', 74), R(X, -20 - 9 * w)); p['lowerarm_r'] = R(X, -34)
    return p, -.035 + .015 * abs(S(t, .12))
def sprint(t):
    p, lift = run(t)
    p['spine_02'] = R(X, 24) @ R(Z, 10 * S(t)); p['neck_01'] = R(X, -14); p['head'] = R(X, -10) @ R(Y, 6 * S(t, .2))
    for s, k in (('l', 0), ('r', .5)):
        p['thigh_' + s] = R(X, -16 - 46 * S(t, k))
        p['upperarm_' + s] = (('down', 62), R(X, -52 + 30 * S(t, k))); p['lowerarm_' + s] = R(X, -32 + 12 * S(t, k + .2))
    return p, lift
def lumber(t):
    w = S(t)
    p = {'spine_01': R(X, 9) @ R(Y, 7 * w), 'spine_02': R(X, 9) @ R(Z, 13 * w), 'neck_01': R(X, -8), 'head': R(X, -6) @ R(Z, -8 * w)}
    for s, k in (('l', 0), ('r', .5)):
        v = S(t, k)
        p['thigh_' + s] = R(X, -9 - 27 * v); p['calf_' + s] = R(X, 18 + 20 * max(0, S(t, k + .28))); p['foot_' + s] = R(X, -6)
        p['upperarm_' + s] = (('down', 58), R(X, 26 * v)); p['lowerarm_' + s] = R(X, -30 - 8 * v)
    return p, -.04 + .03 * abs(S(t, .12))
def swipe(t):
    p = {'spine_01': R(X, 12 + 4 * S(2 * t)), 'spine_02': R(Z, 24 * S(t)), 'neck_01': R(X, -6), 'head': R(X, -4) @ R(Y, 8 * S(t))}
    for s, k, f in (('l', 0, -22), ('r', .5, 12)):
        up = .5 + .5 * S(t, k)
        p['thigh_' + s] = R(X, f); p['calf_' + s] = R(X, 16); p['foot_' + s] = R(X, -f - 16)
        p['upperarm_' + s] = (('down', 60), R(X, -50 - 85 * up)); p['lowerarm_' + s] = R(X, -12 - 50 * up)
    return p, -.05
def pound(t):
    up = .5 - .5 * math.cos(2 * math.pi * min(1, t / .62)) if t < .62 else 0  # a slow lift, then down hard
    up = up ** .7
    p = {'spine_01': R(X, 26 - 34 * up), 'spine_02': R(X, 14 - 18 * up), 'neck_01': R(X, -14 + 8 * up), 'head': R(X, -8)}
    for s, f in (('l', -24), ('r', 10)):
        p['thigh_' + s] = R(X, f - 8 * (1 - up)); p['calf_' + s] = R(X, 26 - 10 * up); p['foot_' + s] = R(X, -f - 16)
        p['upperarm_' + s] = (('down', 68), R(X, -52 - 105 * up)); p['lowerarm_' + s] = R(X, -14 - 42 * up)
    return p, -.07 + .03 * up
def crawl(t):
    p = {'pelvis': R(X, 82) @ R(Z, 5 * S(t)), 'spine_01': R(X, -8) @ R(Z, 8 * S(t)), 'spine_03': R(X, -10), 'neck_01': R(X, -26), 'head': R(X, -28) @ R(Y, 8 * S(t, .25))}
    for s, k in (('l', 0), ('r', .5)):
        v = S(t, k)
        p['upperarm_' + s] = (('down', 62), R(X, -112 - 42 * v)); p['lowerarm_' + s] = R(X, -38 + 30 * v)
        p['thigh_' + s] = R(X, 2 - 7 * v); p['calf_' + s] = R(X, 8 + 6 * v)
    return p, -.80
def drag(t):
    p, lift = crawl(t)
    for s in 'lr': p['upperarm_' + s] = (('down', 40), R(X, -140 - 22 * S(t, 0 if s == 'l' else .5)))
    return p, -.70
DEAD = {'Shamble': (shamble, 40), 'Swipe': (swipe, 34), 'Crawl': (crawl, 44)}
PEOPLE = {'Run': (run, 20), 'Cower': (cower, 90), 'Walk': (walk, 32), 'Hobble': (hobble, 34)}
CLIPS = {'Civilian': PEOPLE, 'Soldier': {'Run': (rifle, 20), 'Aim': (aim, 90)}, 'Dummy': {},
         'Walker': {**DEAD, 'Jog': (sprint, 24)}, 'Sprinter': {**DEAD, 'Jog': (sprint, 24), 'Sprint': (sprint, 11)}, 'Hulk': {'Lumber': (lumber, 46), 'Pound': (pound, 48), 'Crawl': (drag, 50)}} # the dummy stands in its rest pose
def clips_for(name): return CLIPS.get(name.split('_')[0], PEOPLE)

def reach(arm, pose):
    """Turns hand positions into arm rotations, elbows low and out."""
    M = arm.matrix_world; B = arm.data.bones
    at = lambda b: M @ b.head_local
    turn, pos = {}, {}
    for b in B: # parents come first
        q = pose.get(b.name, Quaternion())
        up = b.parent
        turn[b.name] = (turn[up.name] if up else Quaternion()) @ (q if isinstance(q, Quaternion) else Quaternion())
        pos[b.name] = pos[up.name] + turn[up.name] @ (at(b) - at(up)) if up else at(b)
    size = at(B['head']).z / 1.55
    for s, want in pose.pop('hands').items():
        side = 1 if s == 'l' else -1
        U, L, H = (B[n + '_' + s] for n in ('upperarm', 'lowerarm', 'hand'))
        a, c = (at(L) - at(U)).length, (at(H) - at(L)).length
        S0 = pos[U.name]; d = pos['neck_01'] + want * size - S0
        far = min(d.length, (a + c) * .985); d.normalize()
        along = (a * a - c * c + far * far) / (2 * far)
        pole = Vector((side * .45, .1, -1)); pole = (pole - d * pole.dot(d)).normalized()
        E = d * along + pole * math.sqrt(max(a * a - along * along, 0))
        GU = (at(L) - at(U)).rotation_difference(E)
        GL = (at(H) - at(L)).rotation_difference(d * far - E)
        pose[U.name] = turn[U.parent.name].inverted() @ GU
        pose[L.name] = GU.inverted() @ GL

def part_hands(arm):
    """Some models have a hand grown into the thigh. Gives each such point to one side or the other and cuts between them."""
    import bmesh
    for me in [o for o in bpy.data.objects if o.type == 'MESH']:
        names = {g.index: g.name for g in me.vertex_groups}
        kind = lambda n: 'arm' if n.startswith(('hand', 'lowerarm', 'thumb', 'index', 'middle', 'ring', 'pinky')) else 'leg' if n.startswith(('thigh', 'calf', 'pelvis')) else ''
        side = {}
        for v in me.data.vertices:
            w = {'arm': 0, 'leg': 0}
            for g in v.groups:
                if kind(names[g.group]): w[kind(names[g.group])] += g.weight
            side[v.index] = '' if max(w.values()) < .5 else max(w, key=w.get)
            if min(w.values()) > 0:
                lose = min(w, key=w.get); keep = [(g.group, g.weight) for g in v.groups if kind(names[g.group]) != lose]
                total = sum(x for _, x in keep)
                for g in [g.group for g in v.groups]: me.vertex_groups[g].remove([v.index])
                for g, x in keep: me.vertex_groups[g].add([v.index], x / total, 'REPLACE')
        bm = bmesh.new(); bm.from_mesh(me.data)
        cut = [f for f in bm.faces if {'arm', 'leg'} <= {side[v.index] for v in f.verts}]
        if cut: bmesh.ops.delete(bm, geom=cut, context='FACES_ONLY'); bm.to_mesh(me.data)
        bm.free(); print('PARTED', me.name, len(cut), 'faces')

def export(path, anim):
    bpy.ops.object.select_all(action='SELECT')
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={'ARMATURE', 'MESH'}, add_leaf_bones=False, bake_anim=anim, bake_anim_use_all_actions=False,
        bake_anim_use_nla_strips=False, bake_anim_simplify_factor=0, mesh_smooth_type='FACE', armature_nodetype='NULL')

for f in sorted(os.listdir(SRC)):
    if not f.lower().endswith('.fbx'): continue
    name = os.path.splitext(f)[0].strip('_')
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=os.path.join(SRC, f))
    arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
    bpy.context.scene.render.fps = FPS  # the import resets it
    bpy.context.view_layer.update()
    A = arm.matrix_world.to_quaternion(); scale = arm.matrix_world.to_scale().x
    part_hands(arm)
    export(os.path.join(OUT, name + '.fbx'), False)
    bpy.context.view_layer.objects.active = arm
    for b in arm.pose.bones: b.rotation_mode = 'QUATERNION'
    tall = (arm.matrix_world @ arm.data.bones['head'].head_local).z / 1.55
    for clip, (fn, frames) in clips_for(name).items():
        track = []
        arm.animation_data_clear()
        for act in list(bpy.data.actions): bpy.data.actions.remove(act)
        arm.animation_data_create().action = bpy.data.actions.new(clip)
        sc = bpy.context.scene; sc.frame_start = 0; sc.frame_end = frames
        for n in range(frames + 1):
            pose, lift = fn(n / frames)
            if 'hands' in pose: reach(arm, pose)
            for b in arm.pose.bones:
                rest = A @ b.bone.matrix_local.to_quaternion()
                q = pose.get(b.name, Quaternion())
                if isinstance(q, tuple):
                    side = 1 if b.name.endswith('_l') else -1
                    d = A @ (b.bone.tail_local - b.bone.head_local)
                    now = math.degrees(math.atan2(-d.z, abs(d.x)))
                    q = q[1] @ R(Y, side * (q[0][1] - now))
                b.rotation_quaternion = rest.inverted() @ q @ rest
                b.keyframe_insert('rotation_quaternion', frame=n)
            pel = arm.pose.bones['pelvis']
            pel.location = (A @ pel.bone.matrix_local.to_quaternion()).inverted() @ Vector((0, 0, lift * (tall if name[0] in 'WH' or name.startswith('Spr') else 1) / scale))
            pel.keyframe_insert('location', frame=n)
            bpy.context.view_layer.update()
            track.append([(arm.matrix_world @ arm.pose.bones[b].head)[:] for b in (('hand_l', 'hand_r') if clip == 'Crawl' else ('foot_l', 'foot_r'))])
        export(os.path.join(OUT, f'{name}_{clip}.fbx'), True)
        # How fast the ground goes by: two steps, each as long as one foot (or hand) swings, in one round of the clip.
        swing = [max(q[k][1] for q in track) - min(q[k][1] for q in track) for k in (0, 1)]
        print('PACE', name, clip, 'speed %.0f cm/s' % (100 * sum(swing) / (frames / FPS)), 'lowest %.2f' % min(q[2] for f_ in track for q in f_))
        if os.environ.get('ZVA_LOOK'):
            sc.render.engine = 'BLENDER_WORKBENCH'; sc.render.resolution_x = sc.render.resolution_y = 260; sc.display.shading.light = 'STUDIO'; sc.display.shading.show_cavity = True
            cam = bpy.data.objects.get('Look') or bpy.data.objects.new('Look', bpy.data.cameras.new('Look'))
            if cam.name not in sc.collection.objects: sc.collection.objects.link(cam)
            cam.data.type = 'ORTHO'; cam.data.ortho_scale = 2.9 * tall
            cam.location = Vector((5, -3.2, 2.4)) * tall + Vector((0, 0, .6 * tall)); cam.rotation_euler = (Vector((0, 0, .85 * tall)) - cam.location).to_track_quat('-Z', 'Y').to_euler(); sc.camera = cam
            for i in range(4): sc.frame_set(round(frames * i / 4)); sc.render.filepath = os.path.join(OUT, f'look_{name}_{clip}_{i}.png'); bpy.ops.render.render(write_still=True)
            cam.select_set(False)
    print('CLIPS', name, 'bones', len(arm.pose.bones), 'scale', round(scale, 4))
