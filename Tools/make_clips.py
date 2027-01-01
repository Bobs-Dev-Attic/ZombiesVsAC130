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
PEOPLE = {'Run': (run, 20), 'Cower': (cower, 90)}
CLIPS = {'Civilian': PEOPLE, 'Soldier': {'Run': (rifle, 20), 'Aim': (aim, 90)}, 'Dummy': {}} # the dummy stands in its rest pose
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
    export(os.path.join(OUT, name + '.fbx'), False)
    bpy.context.view_layer.objects.active = arm
    for b in arm.pose.bones: b.rotation_mode = 'QUATERNION'
    for clip, (fn, frames) in clips_for(name).items():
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
            pel.location = (A @ pel.bone.matrix_local.to_quaternion()).inverted() @ Vector((0, 0, lift / scale))
            pel.keyframe_insert('location', frame=n)
        export(os.path.join(OUT, f'{name}_{clip}.fbx'), True)
    print('CLIPS', name, 'bones', len(arm.pose.bones), 'scale', round(scale, 4))
