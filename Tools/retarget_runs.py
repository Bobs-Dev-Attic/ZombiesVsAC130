"""Puts Mixamo clips (no skin needed) onto characters with Unreal bone names. Both must rest in a T-pose.
blender -b --factory-startup -P Tools/retarget_runs.py -- <clips folder> <characters folder>
Writes <character>_<clip>.fbx beside each character."""
import bpy, os, sys
from mathutils import Quaternion, Vector
SRC, DST = sys.argv[-2:]
WANT = {'Civilian': ('Slow_Run', 'Injured_Run'), 'Zombie': ('Injured_Run', 'Drunk_Run_Forward', 'Running', 'Fast_Run')}
MAP = {'Hips': ['pelvis'], 'Spine': ['spine_01', 'spine_02'], 'Spine1': ['spine_03', 'spine_04'], 'Spine2': ['spine_05'], 'Neck': ['neck_01', 'neck_02'], 'Head': ['head']}
for S, s in (('Left', '_l'), ('Right', '_r')):
    for a, b in dict(Shoulder='clavicle', Arm='upperarm', ForeArm='lowerarm', Hand='hand', UpLeg='thigh', Leg='calf', Foot='foot', ToeBase='ball').items(): MAP[S + a] = [b + s]

def load(path):
    old = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=path)
    bpy.context.view_layer.update()
    return next(o for o in bpy.data.objects if o not in old and o.type == 'ARMATURE')

clips = {}
bpy.ops.wm.read_factory_settings(use_empty=True)
for c in sorted({c for v in WANT.values() for c in v}):
    a = load(os.path.join(SRC, c + '.fbx')); W = a.matrix_world.copy(); Q = W.to_quaternion()
    name = {b.name.split(':')[-1]: b.name for b in a.data.bones}
    rest = {k: Q @ a.data.bones[name[k]].matrix_local.to_quaternion() for k in MAP}
    hip0 = W @ a.data.bones[name['Hips']].head_local
    r = a.animation_data.action.frame_range; frames = []
    for i in range(int(r[0]), int(r[1]) + 1):
        bpy.context.scene.frame_set(i)
        pb = a.pose.bones
        frames.append(({k: Q @ pb[name[k]].matrix.to_quaternion() @ rest[k].inverted() for k in MAP}, (W @ pb[name['Hips']].head - hip0) / hip0.z))
    clips[c] = (frames, bpy.context.scene.render.fps)

for f in sorted(os.listdir(DST)):
    who = os.path.splitext(f)[0]
    kind = who.rstrip('0123456789').rstrip('_')
    if kind not in WANT: continue
    for c in WANT[kind]:
        frames, fps = clips[c]
        bpy.ops.wm.read_factory_settings(use_empty=True)
        a = load(os.path.join(DST, f))
        for o in list(bpy.data.objects):
            if o.type == 'MESH': bpy.data.objects.remove(o)
        sc = bpy.context.scene; sc.render.fps = fps; sc.frame_start = 0; sc.frame_end = len(frames) - 1
        a.animation_data_clear(); a.animation_data_create().action = bpy.data.actions.new(c)
        W = a.matrix_world; Q = W.to_quaternion(); scale = W.to_scale().x
        rest = {b.name: Q @ b.matrix_local.to_quaternion() for b in a.data.bones}
        hip = (W @ a.data.bones['pelvis'].head_local).z
        src = {t: k for k, v in MAP.items() for t in v}
        for n, (delta, move) in enumerate(frames):
            got = {}
            for b in a.data.bones: # parents come first
                up = got[b.parent.name] if b.parent else Quaternion()
                got[b.name] = delta[src[b.name]] if b.name in src else up
                p = a.pose.bones[b.name]; p.rotation_mode = 'QUATERNION'
                p.rotation_quaternion = rest[b.name].inverted() @ up.inverted() @ got[b.name] @ rest[b.name]
                p.keyframe_insert('rotation_quaternion', frame=n)
            p = a.pose.bones['pelvis']
            p.location = rest['pelvis'].inverted() @ (move * hip / scale)
            p.keyframe_insert('location', frame=n)
        bpy.ops.object.select_all(action='SELECT')
        bpy.ops.export_scene.fbx(filepath=os.path.join(DST, f'{who}_{c}.fbx'), use_selection=True, object_types={'ARMATURE'}, add_leaf_bones=False, bake_anim=True, bake_anim_use_all_actions=False,
            bake_anim_use_nla_strips=False, bake_anim_simplify_factor=0, armature_nodetype='NULL')
        print('RETARGET', who, c, len(frames), 'frames', 'scale', round(scale, 4), 'hip', round(hip, 2))
