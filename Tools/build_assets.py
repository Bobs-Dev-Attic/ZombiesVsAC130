"""Rebuilds the game's materials and empty base map. Run through UnrealEditor-Cmd -run=pythonscript."""
import unreal as u
M = u.MaterialEditingLibrary
A = u.EditorAssetLibrary
T = u.AssetToolsHelpers.get_asset_tools()
P = u.MaterialProperty
DIR = '/Game/Materials'

def fresh(name, cls, factory):
    path = f'{DIR}/{name}'
    if A.does_asset_exist(path):
        asset = A.load_asset(path)
        if isinstance(asset, u.Material):
            M.delete_all_material_expressions(asset)
        return asset
    return T.create_asset(name, DIR, cls, factory)

mpc = fresh('MPC_Sensor', u.MaterialParameterCollection, u.MaterialParameterCollectionFactoryNew())
ps = []
for n in ('Thermal', 'BlackHot', 'White'):
    p = u.CollectionScalarParameter()
    p.set_editor_property('parameter_name', n)
    p.set_editor_property('default_value', 0.0)
    ps.append(p)
# Replacing the parameters gives them new ids and breaks every material that uses them, so only do it once.
if len(mpc.get_editor_property('scalar_parameters')) != 3:
    mpc.set_editor_property('scalar_parameters', ps)
    A.save_loaded_asset(mpc)

class G:
    def __init__(s, name, **props):
        s.m = fresh(name, u.Material, u.MaterialFactoryNew())
        for k, v in props.items():
            s.m.set_editor_property(k, v)
        s.y = 0
    def n(s, cls, **props):
        s.y += 90
        e = M.create_material_expression(s.m, getattr(u, 'MaterialExpression' + cls), -900, s.y)
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e
    def op(s, cls, a, b, pins=('A', 'B')):
        e = s.n(cls)
        for x, pin in ((a, pins[0]), (b, pins[1])):
            assert M.connect_material_expressions(x, '', e, pin), (cls, pin)
        return e
    def k(s, v): return s.n('Constant', r=v)
    def sensor(s, n): return s.n('CollectionParameter', collection=mpc, parameter_name=n)
    def lerp(s, a, b, t):
        e = s.n('LinearInterpolate')
        for x, pin in ((a, 'A'), (b, 'B'), (t, 'Alpha')):
            assert M.connect_material_expressions(x, '', e, pin), ('lerp', pin)
        return e
    def out(s, e, prop): assert M.connect_material_property(e, '', prop), prop
    def done(s):
        M.recompile_material(s.m)
        A.save_loaded_asset(s.m)

# Scenery (heat under .4) stays in a narrow quiet band. The dead (.62) stand far above it and the living (1) further still.
HEAT = '''
float h = saturate(H);
float cool = saturate(h / .4), body = smoothstep(.42, .62, h), live = smoothstep(.66, .95, h);
float white = .006 + .034 * cool * cool + .36 * body + .6 * live;
float black = lerp(.25 - .13 * cool, .022, body) - .022 * live;
return lerp(white, black, B);
'''
def heat_view(g, heat):
    return custom(g, HEAT, u.CustomMaterialOutputType.CMOT_FLOAT1, H=heat, B=g.sensor('BlackHot'))

def surface(g, color, heat, glow):
    """Daylight colour, or a heat image when the thermal sensor is on."""
    th = g.sensor('Thermal')
    dark = g.op('Multiply', color, g.k(0.05))
    des = g.n('Desaturation')
    M.connect_material_expressions(dark, '', des, '')
    view = heat_view(g, heat)
    g.out(g.lerp(color, des, th), P.MP_BASE_COLOR)
    g.out(g.lerp(g.op('Multiply', color, glow), view, th), P.MP_EMISSIVE_COLOR)
    g.out(g.k(1.0), P.MP_ROUGHNESS)
    g.out(g.k(0.0), P.MP_SPECULAR)

PATTERN = '''
// Draws the outside of a solid object. Lines follow the wall, so any building angle works.
float id = round(Id);
if (id < 0.5) return Col;
float3 N = normalize(Nrm);
bool flat_ = abs(N.z) > 0.7;
float3 T = flat_ ? float3(1,0,0) : normalize(cross(N, float3(0,0,1)));
float2 p = flat_ ? WP.xy : float2(dot(WP, T), WP.z);
float2 sz = id < 1.5 ? float2(95,38) : id < 2.5 ? float2(900,42) : id < 3.5 ? float2(200,170) : id < 4.5 ? float2(80,60) : id < 5.5 ? float2(200,200) : float2(275,275);
float2 q = p / sz;
if (id < 1.5 || (id > 3.5 && id < 4.5)) q.x += fmod(abs(floor(q.y)), 2) * 0.5;
float2 cell = floor(q), f = frac(q);
float h = frac(sin(dot(cell, float2(12.9898, 78.233))) * 43758.5453);
float2 w = max(fwidth(p) / sz, 1e-4), g = 4.0 / sz, e = min(f, 1 - f);
float2 l = 1 - smoothstep(g, g + w, e);
float joint = (id > 1.5 && id < 2.5) ? l.y : max(l.x, l.y);
float fade = saturate(1.5 - max(w.x, w.y) * 2.2);
float3 mortar = id < 1.5 ? float3(.34,.31,.27) : Col * .42;
float stain = 0.85 + 0.15 * sin(p.x * .011 + 3 * sin(p.y * .007));
float3 c = Col * stain * (1 + (h - .5) * .5 * fade);
if (id > 5.5) { float cr = abs(sin(p.x * .023 + 2.2 * sin(p.y * .017)) ); c *= lerp(.55, 1, smoothstep(0, .06, cr)); joint *= .5; }
return lerp(c, mortar, joint * fade * .85);
'''

def custom(g, code, out, **pins):
    e = g.n('Custom', code=code, output_type=out)
    ins = []
    for name in pins:
        c = u.CustomInput()
        c.set_editor_property('input_name', name)
        ins.append(c)
    e.set_editor_property('inputs', ins)
    for name, src in pins.items():
        assert M.connect_material_expressions(src, '', e, name), name
    return e

def world_pos(g):
    t = g.n('TruncateLWC')
    assert M.connect_material_expressions(g.n('WorldPosition'), '', t, '')
    return t

F3 = u.CustomMaterialOutputType.CMOT_FLOAT3
def snowed(g, col, share):
    """Lying snow on whatever faces up, as much of it as share says."""
    return custom(g, 'return lerp(Col, float3(.56, .60, .67), saturate(W * Sh) * smoothstep(.55, .85, normalize(N).z));', F3, Col=col, W=g.sensor('White'), Sh=share, N=g.n('VertexNormalWS'))
g = G('M_Inst', used_with_instanced_static_meshes=True)
surface(g, snowed(g, custom(g, PATTERN, F3, Col=g.n('PerInstanceCustomData3Vector', data_index=0), Id=g.n('PerInstanceCustomData', data_index=5), WP=world_pos(g), Nrm=g.n('VertexNormalWS')), custom(g, 'return Id < .5 ? 0 : Id > 5.5 ? .5 : .92;', u.CustomMaterialOutputType.CMOT_FLOAT1, Id=g.n('PerInstanceCustomData', data_index=5))), g.n('PerInstanceCustomData', data_index=3), g.n('PerInstanceCustomData', data_index=4))
g.done()

g = G('M_Param', used_with_skeletal_mesh=True, used_with_instanced_static_meshes=True)
surface(g, g.n('VectorParameter', parameter_name='Color', default_value=u.LinearColor(.5, .5, .5, 1)),
        g.n('ScalarParameter', parameter_name='Heat', default_value=.2), g.n('ScalarParameter', parameter_name='Glow', default_value=0.))
g.done()

# Imported characters: their own small colour picture by day, body heat on thermal.
g = G('M_Char', used_with_skeletal_mesh=True, tangent_space_normal=False)
tex = g.n('TextureSampleParameter2D', parameter_name='Color')
surface(g, g.op('Multiply', tex, g.n('ScalarParameter', parameter_name='Bright', default_value=1.)), g.n('ScalarParameter', parameter_name='Heat', default_value=1.), g.k(0.))
# One flat normal per triangle, so detailed models match the faceted world.
g.out(custom(g, 'float3 n = cross(ddy(WP), ddx(WP)); return normalize(n + 1e-9);', F3, WP=world_pos(g)), P.MP_NORMAL)
g.done()

def vcol(g):
    vc = g.n('VertexColor')
    pw = g.n('Power', const_exponent=2.2)
    assert M.connect_material_expressions(vc, '', pw, 'Base')
    return vc, pw

g = G('M_Vert')
vc, col = vcol(g)
al = g.n('ComponentMask', r=True, g=False, b=False, a=False)
assert M.connect_material_expressions(vc, 'A', al, '')
col = snowed(g, col, al) # the alpha says how much snow may lie there
surface(g, col, g.n('ScalarParameter', parameter_name='Heat', default_value=.12), g.k(0.))
g.done()

# Props with shades of their own: the vertex colour times the colour of each copy.
g = G('M_Prop', used_with_instanced_static_meshes=True)
_, col = vcol(g)
surface(g, snowed(g, g.op('Multiply', col, g.n('PerInstanceCustomData3Vector', data_index=0)), g.k(.75)), g.n('PerInstanceCustomData', data_index=3), g.n('PerInstanceCustomData', data_index=4))
g.done()

# Water: rolling facets, no textures.
# The vertex colour's alpha says whether it flows (south, +Y) or only ripples.
FLOW = 'float2 q = WP.xy / 420; q.y -= T * Fl * .55; '
g = G('M_Water', tangent_space_normal=False)
vc, col = vcol(g)
flow = g.n('ComponentMask', r=True, g=False, b=False, a=False)
assert M.connect_material_expressions(vc, 'A', flow, '')
wp, now = world_pos(g), g.n('Time')
col = custom(g, FLOW + 'q.x += q.y * .5; float2 c = floor(q), f = frac(q); float h = frac(sin(dot(c, float2(12.99, 78.23)) + (f.x > f.y ? 3.1 : 0)) * 43758.5);'
             'float2 s = WP.xy / float2(150, 760); s.y -= T * .62; s.x += floor(s.y) * .37; float k = frac(sin(dot(floor(s), float2(41.3, 289.1))) * 9137.3);'
             'float2 e = abs(frac(s) - .5); return Col * lerp(1, .74 + .52 * h, Fl) + Fl * step(.955, k) * step(e.x * .9 + e.y, .46) * float3(.20, .25, .25);', F3, WP=wp, T=now, Fl=flow, Col=col)
surface(g, col, g.k(.16), g.k(0.))
g.out(g.k(.28), P.MP_ROUGHNESS)
g.out(g.k(.6), P.MP_SPECULAR)
g.out(custom(g, FLOW + 'q.x += q.y * .5; float2 c = floor(q), f = frac(q); float a = dot(c, float2(1.7, 2.9)) + (f.x > f.y ? 1.3 : 0); return normalize(float3(.035 * sin(a + T * 1.1), .035 * cos(a * 1.3 + T * .9), 1));',
             F3, WP=wp, T=now, Fl=flow), P.MP_NORMAL)
g.done()

g = G('M_Sky', shading_model=u.MaterialShadingModel.MSM_UNLIT, two_sided=True)
_, col = vcol(g)
g.out(g.lerp(col, g.k(.02), g.sensor('Thermal')), P.MP_EMISSIVE_COLOR)
g.done()

# The Earth from space and the inside of the cabin: lit by a sun of its own, whatever the landscape's is doing.
# Vertex alpha: 1 ordinary, a half shines on the night side only, 0 always shines.
g = G('M_Space', shading_model=u.MaterialShadingModel.MSM_UNLIT, two_sided=True)
vc, col = vcol(g)
al = g.n('ComponentMask', r=True, g=False, b=False, a=False)
assert M.connect_material_expressions(vc, 'A', al, '')
v3 = lambda name, *c: g.n('VectorParameter', parameter_name=name, default_value=u.LinearColor(*c, 1))
g.out(custom(g, 'float d = dot(normalize(Nrm), normalize(Sun)); float3 lit = Col * (Amb + saturate(d) * Pow); return A > .75 ? lit : A > .25 ? Col * 2.2 * (1 - smoothstep(-.12, .12, d)) : Col * 1.6;',
             F3, Nrm=g.n('VertexNormalWS'), Sun=v3('Sun', -.6, -.6, .4), Amb=v3('Shade', .03, .04, .07), Pow=g.n('ScalarParameter', parameter_name='Power', default_value=2.2), Col=col, A=al), P.MP_EMISSIVE_COLOR)
g.done()

# The glow of the air around the globe: nothing at the outer edge, strongest at the horizon, thin in the middle.
g = G('M_Air', shading_model=u.MaterialShadingModel.MSM_UNLIT, blend_mode=u.BlendMode.BLEND_ADDITIVE)
g.out(custom(g, 'float3 n = normalize(Nrm); float m = saturate(dot(n, normalize(V))); float s = saturate(dot(n, normalize(Sun)) * .8 + .45); return float3(.10, .36, 1) * smoothstep(0, .34, m) * pow(1 - m, 2.4) * 2.6 * s;',
             F3, Nrm=g.n('VertexNormalWS'), V=g.n('CameraVectorWS'), Sun=g.n('VectorParameter', parameter_name='Sun', default_value=u.LinearColor(-.6, -.6, .4, 1))), P.MP_EMISSIVE_COLOR)
g.done()

# Smoke, dust and fireballs: a second colour, packed in slot 5, shades the underside. Negative means it glows.
PUFF = '''
float v = abs(Pk) - 1;
if (abs(Pk) < 0.5) return float4(Col, 0);
float b = floor(v / 65536), g = floor((v - b * 65536) / 256), r = v - b * 65536 - g * 256;
float3 low = float3(r, g, b) / 255; low *= low;
float t = smoothstep(-0.75, 0.55, normalize(Nrm).z);
return float4(Pk < 0 ? Col : lerp(low, Col, t), 0) + 0;
'''
GLOW = '''
if (Pk > -0.5) return 0;
float v = -Pk - 1;
float b = floor(v / 65536), g = floor((v - b * 65536) / 256), r = v - b * 65536 - g * 256;
float3 low = float3(r, g, b) / 255; low *= low;
return low * pow(1 - smoothstep(-0.9, 0.35, normalize(Nrm).z), 1.5);
'''
# Soft balls: thin at the rim, and thinner with age. The mesh keeps a round normal in its vertex colours, so the
# edges are smooth although the faces are flat. Slot 3 holds the heat, and the opacity in steps of two above it.
def to_world(g, v):
    t = g.n('Transform', transform_source_type=u.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_INSTANCE, transform_type=u.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    assert M.connect_material_expressions(v, '', t, '')
    return t
F1 = u.CustomMaterialOutputType.CMOT_FLOAT1
g = G('M_Puff', used_with_instanced_static_meshes=True, blend_mode=u.BlendMode.BLEND_TRANSLUCENT,
      translucency_lighting_mode=u.TranslucencyLightingMode.TLM_VOLUMETRIC_NON_DIRECTIONAL)
_, pw = vcol(g)
rnd = to_world(g, custom(g, 'return C * 2 - 1;', F3, C=pw))
c3 = lambda: g.n('PerInstanceCustomData3Vector', data_index=0)
pk = lambda: g.n('PerInstanceCustomData', data_index=5)
glow = lambda: g.n('PerInstanceCustomData', data_index=4)
both = g.n('PerInstanceCustomData', data_index=3)
heat = custom(g, 'return H - 2 * floor(H / 2 + .0001);', F1, H=both)
# How squarely the ball is seen: 1 in the middle, 0 at the rim. A little of the flat faces keeps it from looking like fog.
face = custom(g, 'float3 v = normalize(V); return saturate(lerp(dot(normalize(R), v), dot(normalize(N), v), .22));', F1, R=rnd, V=g.n('CameraVectorWS'), N=g.n('VertexNormalWS'))
mix = custom(g, 'return normalize(lerp(normalize(R), normalize(N), .35));', F3, R=rnd, N=g.n('VertexNormalWS'))
col = custom(g, PUFF.replace('float4(Col, 0)', 'Col').replace('float4(Pk < 0 ? Col : lerp(low, Col, t), 0) + 0', '(Pk < 0 ? Col : lerp(low, Col, t)) * lerp(.72, 1.12, t)'), F3, Col=c3(), Pk=pk(), Nrm=mix)
surface(g, col, heat, glow())
# Fire runs from its own colour in the middle to a deep orange at the rim, and lights the smoke from underneath.
lit = g.op('Add', custom(g, 'return C * G * lerp(float3(.95, .30, .07), 1, smoothstep(.2, .85, F));', F3, C=col, G=glow(), F=face), custom(g, GLOW, F3, Pk=pk(), Nrm=mix))
# Flash and fire stay hot; smoke and dust drop to scenery level, so the dead show against them.
cooled = custom(g, 'return H * lerp(.55, 1, smoothstep(.6, .9, H));', F1, H=heat)
g.out(g.lerp(lit, heat_view(g, cooled), g.sensor('Thermal')), P.MP_EMISSIVE_COLOR)
soft = g.n('DepthFade', fade_distance_default=70.)
assert M.connect_material_expressions(custom(g, 'return saturate(floor(H / 2 + .0001) / 31) * smoothstep(.06, lerp(.8, .5, saturate(G * .3)), F);', F1, H=both, F=face, G=glow()), '', soft, 'Opacity')
g.out(soft, P.MP_OPACITY)
g.done()

# Flames: pale yellow at the root, orange, then deep red at the tip, where they thin out to nothing. Slot 5 keeps lightning solid.
g = G('M_Flame', shading_model=u.MaterialShadingModel.MSM_UNLIT, two_sided=True, used_with_instanced_static_meshes=True, blend_mode=u.BlendMode.BLEND_TRANSLUCENT)
h_ = g.n('ComponentMask', r=True, g=False, b=False, a=False)
vc, pw = vcol(g)
M.connect_material_expressions(pw, '', h_, '')
ramp = custom(g, 'float3 c = lerp(float3(1,.78,.28), float3(1,.30,.035), smoothstep(.02,.45,H)); c = lerp(c, float3(.55,.05,.008), smoothstep(.45,1,H)); return c * G * lerp(1.15, .7, H);', F3, H=h_, G=g.n('PerInstanceCustomData', data_index=4))
g.out(g.lerp(ramp, g.lerp(g.k(1.), g.k(.0), g.sensor('BlackHot')), g.sensor('Thermal')), P.MP_EMISSIVE_COLOR)
side = to_world(g, custom(g, 'return float3(C.yz * 2 - 1, 0);', F3, C=pw))
g.out(custom(g, 'if (L > .5) return 1; float e = abs(dot(normalize(S.xy + 1e-4), normalize(V.xy + 1e-4))); return .92 * smoothstep(.08, .75, e) * (1 - smoothstep(.35, 1, H)) * smoothstep(-.02, .1, H);',
             F1, S=side, V=g.n('CameraVectorWS'), H=h_, L=g.n('PerInstanceCustomData', data_index=5)), P.MP_OPACITY)
g.done()

F2 = u.CustomMaterialOutputType.CMOT_FLOAT2
def bend(g, code):
    """Clear air that shifts the picture behind it. Offsets are fractions of the screen."""
    g.m.set_editor_property('refraction_method', u.RefractionMode.RM_2D_OFFSET)
    g.out(custom(g, code, F2, N=g.n('VertexNormalWS'), V=g.n('CameraVectorWS'), WP=world_pos(g), T=g.n('Time'), S=g.n('PerInstanceCustomData', data_index=3)), P.MP_REFRACTION)

# Shockwave ring on the ground: thin white edge, strong bend.
g = G('M_Shock', shading_model=u.MaterialShadingModel.MSM_UNLIT, two_sided=True,
      blend_mode=u.BlendMode.BLEND_TRANSLUCENT, used_with_instanced_static_meshes=True)
g.out(g.n('PerInstanceCustomData3Vector', data_index=0), P.MP_EMISSIVE_COLOR)
g.out(g.op('Multiply', g.n('PerInstanceCustomData', data_index=3), g.k(.6)), P.MP_OPACITY)
bend(g, 'float3 n = mul(normalize(N), (float3x3)ResolvedView.TranslatedWorldToView); return float2(n.x, -n.y) * .05 * S;')
g.done()

# Pressure dome: a clear bubble whose rim bends the picture behind it.
g = G('M_ShockDome', shading_model=u.MaterialShadingModel.MSM_UNLIT, two_sided=False,
      blend_mode=u.BlendMode.BLEND_TRANSLUCENT, used_with_instanced_static_meshes=True)
g.out(g.n('PerInstanceCustomData3Vector', data_index=0), P.MP_EMISSIVE_COLOR)
g.out(g.op('Multiply', g.op('Multiply', g.n('Fresnel', exponent=3.5), g.n('PerInstanceCustomData', data_index=3)), g.k(.22)), P.MP_OPACITY)
bend(g, 'float3 n = mul(normalize(N), (float3x3)ResolvedView.TranslatedWorldToView); float f = 1 - saturate(dot(normalize(N), V)); return float2(n.x, -n.y) * f * f * .085 * S;')
g.done()

# Heat haze: rising ripples, fading out towards the edge of the patch.
g = G('M_Haze', shading_model=u.MaterialShadingModel.MSM_UNLIT, two_sided=False,
      blend_mode=u.BlendMode.BLEND_TRANSLUCENT, used_with_instanced_static_meshes=True)
g.out(g.k(0.), P.MP_EMISSIVE_COLOR)
g.out(g.k(.002), P.MP_OPACITY)
bend(g, 'float m = saturate(dot(normalize(N), V)); m = m * m; float a = WP.z * .021 - T * 9; float2 w = float2(sin(a + sin(WP.x * .017 + T * 2.3) * 2.1) + .6 * sin(a * 2.3 + WP.y * .031), .7 * sin(a * 1.37 + WP.x * .023 + T * 3.1)); return w * m * .0065 * S;')
g.done()

bad = [n for n in ('MPC_Sensor', 'M_Inst', 'M_Prop', 'M_Param', 'M_Char', 'M_Vert', 'M_Water', 'M_Sky', 'M_Shock', 'M_ShockDome', 'M_Puff', 'M_Flame', 'M_Haze', 'M_Space', 'M_Air') if not A.does_asset_exist(f'{DIR}/{n}')]
assert not bad, bad
if not A.does_asset_exist('/Game/Maps/Training'):
    ok = u.get_editor_subsystem(u.LevelEditorSubsystem).new_level('/Game/Maps/Training')
    u.log(f'ZVA map {ok}')
    u.get_editor_subsystem(u.LevelEditorSubsystem).save_current_level()
u.log('ZVA_ASSETS_DONE')
