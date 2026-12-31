"""Makes lighter copies of /Game/Characters/ZombieN in /Game/Imported/ZombieN for hordes, and writes the skeleton as FBX for retarget_runs.py.
The originals are not changed. Run after build_assets.py."""
import unreal as u
A = u.EditorAssetLibrary
T = u.AssetToolsHelpers.get_asset_tools()
MEL = u.MaterialEditingLibrary
sub = u.get_editor_subsystem(u.SkeletalMeshEditorSubsystem)
ROOT = u.Paths.convert_relative_path_to_full(u.Paths.project_dir())
D = '/Game/Imported'
sp = f'{D}/LOD_Horde'
lod = A.load_asset(sp) if A.does_asset_exist(sp) else T.create_asset('LOD_Horde', D, u.SkeletalMeshLODSettings, u.DataAssetFactory())
groups = []
for share, screen in ((1., 1.), (.16, .4), (.05, .05)):
    g = u.SkeletalMeshLODGroupSettings()
    r = u.SkeletalMeshOptimizationSettings()
    r.set_editor_property('termination_criterion', u.SkeletalMeshTerminationCriterion.SMTC_NUM_OF_TRIANGLES)
    r.set_editor_property('num_of_triangles_percentage', share)
    g.set_editor_property('reduction_settings', r)
    ss = u.PerPlatformFloat(); ss.set_editor_property('default', screen)
    g.set_editor_property('screen_size', ss)
    groups.append(g)
lod.set_editor_property('lod_groups', groups)
A.save_loaded_asset(lod)
for z in ('Zombie1', 'Zombie2', 'Zombie3'):
    d = f'{D}/{z}'
    m = A.load_asset(f'{d}/{z}') if A.does_asset_exist(f'{d}/{z}') else A.duplicate_asset(f'/Game/Characters/{z}/{z}', f'{d}/{z}')
    before = sub.get_num_verts(m, 0)
    t = u.AssetExportTask()
    for k, v in dict(object=m, filename=ROOT + f'Art/Clips/{z}.fbx', automated=True, prompt=False, replace_identical=True, exporter=u.SkeletalMeshExporterFBX(), options=u.FbxExportOption()).items():
        t.set_editor_property(k, v)
    ok = u.Exporter.run_asset_export_task(t)
    m.set_editor_property('lod_settings', lod)
    done = sub.regenerate_lod(m, 3, True, False)
    path = f'{d}/MI_{z}'
    mi = A.load_asset(path) if A.does_asset_exist(path) else T.create_asset(f'MI_{z}', d, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(mi, A.load_asset('/Game/Materials/M_Char'))
    MEL.set_material_instance_texture_parameter_value(mi, 'Color', A.load_asset(f'/Game/Characters/{z}/T_BaseColor'))
    MEL.set_material_instance_scalar_parameter_value(mi, 'Heat', .55)
    MEL.set_material_instance_scalar_parameter_value(mi, 'Bright', 1.5)  # easier to see from altitude
    A.save_loaded_asset(mi)
    mats = []
    for x in m.get_editor_property('materials'):
        x.set_editor_property('material_interface', mi); mats.append(x)
    m.set_editor_property('materials', mats)
    A.save_loaded_asset(m)
    u.log(f'ZVA_L {z} exported={ok} reduced={done} verts {before} -> {[sub.get_num_verts(m, i) for i in range(sub.get_lod_count(m))]}')
