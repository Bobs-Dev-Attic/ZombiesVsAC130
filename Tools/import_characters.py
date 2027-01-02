"""Imports Art/Clips/<name>.fbx and <name>_<clip>.fbx with Art/Source/<name>*BaseColor.png into /Game/Imported.
Run through UnrealEditor-Cmd -run=pythonscript, after build_assets.py. Characters already imported are left alone
unless ZVA_REIMPORT is set."""
import unreal as u, glob, os
ROOT = u.Paths.convert_relative_path_to_full(u.Paths.project_dir())
A = u.EditorAssetLibrary
T = u.AssetToolsHelpers.get_asset_tools()

def run(file, dest, name, opts=None):
    t = u.AssetImportTask()
    for k, v in dict(filename=file, destination_path=dest, destination_name=name, automated=True, replace_existing=True, save=True, options=opts).items():
        t.set_editor_property(k, v)
    T.import_asset_tasks([t])

def options(anim, skeleton=None):
    o = u.FbxImportUI()
    o.set_editor_property('automated_import_should_detect_type', False)
    o.set_editor_property('mesh_type_to_import', u.FBXImportType.FBXIT_ANIMATION if anim else u.FBXImportType.FBXIT_SKELETAL_MESH)
    o.set_editor_property('import_as_skeletal', True)
    o.set_editor_property('import_mesh', not anim)
    o.set_editor_property('import_animations', anim)
    o.set_editor_property('import_materials', False)
    o.set_editor_property('import_textures', False)
    o.set_editor_property('create_physics_asset', not anim)
    if skeleton: o.set_editor_property('skeleton', skeleton)
    return o

def first(folder, cls):
    for p in A.list_assets(folder, recursive=True):
        a = A.load_asset(p)
        if isinstance(a, cls): return a

def clip(file, dest, name, skeleton):
    run(file, dest, name, options(True, skeleton))
    a = A.load_asset(f'{dest}/{name}')
    assert isinstance(a, u.AnimSequence), name
    u.log(f'ZVA_CLIP {name} {a.get_play_length():.2f}s on {a.get_editor_property("skeleton").get_name()}')

AGAIN = bool(os.environ.get('ZVA_REIMPORT'))

# Runs for the zombie packs, whose models are already Unreal assets.
for c in sorted(glob.glob(ROOT + 'Art/Clips/Zombie*_*.fbx')):
    cn = os.path.splitext(os.path.basename(c))[0]
    z = cn.split('_')[0]
    if not AGAIN and A.does_asset_exist(f'/Game/Imported/{z}/{cn}'): continue
    clip(c, f'/Game/Imported/{z}', cn, A.load_asset(f'/Game/Characters/{z}/{z}').get_editor_property('skeleton'))

for f in sorted(g for k in ('Civilian', 'Soldier', 'Dummy', 'Walker', 'Sprinter', 'Hulk') for g in glob.glob(ROOT + f'Art/Clips/{k}_*.fbx')):
    name = os.path.splitext(os.path.basename(f))[0]
    if name.count('_') > 1: continue
    d = f'/Game/Imported/{name}'
    if not AGAIN and A.does_asset_exist(f'{d}/{name}'):
        for c in sorted(glob.glob(ROOT + f'Art/Clips/{name}_*.fbx')):  # only the moves it has not got yet
            cn = os.path.splitext(os.path.basename(c))[0]
            if not A.does_asset_exist(f'{d}/{cn}'): clip(c, d, cn, A.load_asset(f'{d}/{name}').get_editor_property('skeleton'))
        continue
    run(f, d, name, options(False))
    mesh = first(d, u.SkeletalMesh)
    assert mesh, name
    png = glob.glob(ROOT + f'Art/Source/{name}*BaseColor.png')[0]
    run(png, d, f'T_{name}')
    tex = A.load_asset(f'{d}/T_{name}')
    path = f'{d}/MI_{name}'
    mi = A.load_asset(path) if A.does_asset_exist(path) else T.create_asset(f'MI_{name}', d, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew())
    u.MaterialEditingLibrary.set_material_instance_parent(mi, A.load_asset('/Game/Materials/M_Char'))
    u.MaterialEditingLibrary.set_material_instance_texture_parameter_value(mi, 'Color', tex)
    A.save_loaded_asset(mi)
    mats = []
    for m in mesh.get_editor_property('materials'):
        m.set_editor_property('material_interface', mi)
        mats.append(m)
    mesh.set_editor_property('materials', mats)
    if not mesh.get_editor_property('physics_asset'): # needed to fall over when hit
        phys = u.get_editor_subsystem(u.SkeletalMeshEditorSubsystem).create_physics_asset(mesh, True)
        assert phys, name
        A.save_loaded_asset(phys)
    A.save_loaded_asset(mesh)
    for c in sorted(glob.glob(ROOT + f'Art/Clips/{name}_*.fbx')):
        cn = os.path.splitext(os.path.basename(c))[0]
        clip(c, d, cn, mesh.get_editor_property('skeleton'))
    b = mesh.get_bounds()
    u.log(f'ZVA_CHAR {mesh.get_path_name()} half={b.box_extent} centre={b.origin} physics={mesh.get_editor_property("physics_asset") is not None} mats={len(mats)}')
    for p in A.list_assets(d, recursive=True):
        a = A.load_asset(p)
        u.log(f'ZVA_GOT {a.get_class().get_name()} {p}' + (f' {a.get_play_length():.2f}s' if isinstance(a, u.AnimSequence) else ''))
u.log('ZVA_CHARS_DONE')
