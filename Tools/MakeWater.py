"""Build the translucent water material with the Unreal Python commandlet."""
import unreal as u

lib = u.MaterialEditingLibrary
m = u.EditorAssetLibrary.load_asset('/Game/M_ValeWater') if u.EditorAssetLibrary.does_asset_exist('/Game/M_ValeWater') else None
if m:
    lib.delete_all_material_expressions(m)
else:
    m = u.AssetToolsHelpers.get_asset_tools().create_asset(
        'M_ValeWater', '/Game', u.Material, u.MaterialFactoryNew())
assert m
m.set_editor_property('blend_mode', u.BlendMode.BLEND_TRANSLUCENT)
m.set_editor_property('two_sided', True)
m.set_editor_property('translucency_lighting_mode', u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
m.set_editor_property('screen_space_reflections', True)

def node(kind, x, y):
    return lib.create_material_expression(m, kind, x, y)

def link(a, b, name, pin=''):
    assert lib.connect_material_expressions(a, pin, b, name)

def prop(a, name, pin=''):
    assert lib.connect_material_property(a, pin, name)

def custom(name, code, inputs, y):
    c = node(u.MaterialExpressionCustom, -560, y)
    c.set_editor_property('description', name)
    c.set_editor_property('code', code)
    c.set_editor_property('output_type', u.CustomMaterialOutputType.CMOT_FLOAT3)
    pins = []
    for key in inputs:
        item = u.CustomInput()
        item.set_editor_property('input_name', key)
        pins.append(item)
    c.set_editor_property('inputs', pins)
    for key, source in inputs.items():
        link(source, c, key)
    return c

pos = node(u.MaterialExpressionWorldPosition, -1100, -200)
flow = node(u.MaterialExpressionVertexColor, -1100, -440)
clock = node(u.MaterialExpressionTime, -1100, 20)
depth = node(u.MaterialExpressionDepthFade, -1100, 220)
depth.set_editor_property('fade_distance_default', 650.0)
wake = node(u.MaterialExpressionVectorParameter, -1100, 420)
wake.set_editor_property('parameter_name', 'Wake')
strength = node(u.MaterialExpressionScalarParameter, -1100, 650)
strength.set_editor_property('parameter_name', 'Motion')
strength.set_editor_property('default_value', 1.0)
normal = custom('Crossing ripples and swimming wake', '''
float2 p = Place.xy * 0.01;
float t = Seconds * 0.82;
float2 v = p - Ring.xy;
float d = length(v);
float crest = exp(-10.0 * abs(d-Ring.z*2.4)) * saturate(1.0-Ring.z);
float2 slope = float2(0.065*cos(p.x*3.6+p.y*1.3+t) + 0.035*sin(p.x*7.9-p.y*4.2-t*1.7),
                     0.094*sin(p.y*5.5+sin(p.x*2.15-t)-t)+0.051*cos(p.x*2.4+p.y*2.7+t*1.1));
slope += 0.026*sin(p.yx*18.4+p*6.1+t*2.9);
slope += 0.24*crest*v/max(d,0.01);
float2 dir = Current.rg*2-1;
float wave = dot(dir,p)*6.283185 - Seconds*5;
slope += 0.115*dir*cos(wave);
slope += Current.b*0.13*sin(Place.z*0.047+Seconds*12+p.yx*17);
return normalize(float3(slope*Power,1.0));
''', dict(Place=pos, Seconds=clock, Ring=wake, Power=strength, Current=flow), -340)
color = custom('Lake minerals and shoreline foam', '''
float2 p = Place.xy * 0.01;
float t = Seconds*0.78;
float field = sin(p.x*7.4+sin(p.y*4.4+t))+cos(p.y*8.1+sin(p.x*3.6-t));
float rim = saturate(1.0-Deep*18.0+field*0.18);
float3 hue = lerp(float3(0.028,0.61,0.54),float3(0.005,0.095,0.21),sqrt(saturate(Deep)));
float2 dir = Current.rg*2-1;
float slide = dot(dir,p)*6.283185-Seconds*5;
float streams = sin((p.x+p.y)*22.0 + sin((p.x-p.y)*7.0));
float plunge = sin(Place.z*0.047+Seconds*12+streams*1.8);
float foam = Current.b*(0.21+0.12*streams+0.14*plunge);
foam += saturate(length(dir))*0.21*pow(saturate(sin(slide+field*.35)),6.0);
return lerp(hue, float3(0.61,0.97,0.91),saturate(rim*rim+foam));
''', dict(Place=pos, Seconds=clock, Deep=depth, Current=flow), -40)
fresnel = node(u.MaterialExpressionFresnel, -910, 840)
opacity = custom('Optical depth and view angle', '''
float a = saturate(0.19 + Deep*0.57 + Edge*0.53 + saturate(1.0-Deep*18.0)*0.53);
return float3(a,a,a);
''', dict(Deep=depth, Edge=fresnel), 240)
p = u.MaterialProperty
prop(color, p.MP_BASE_COLOR)
prop(normal, p.MP_NORMAL)
prop(opacity, p.MP_OPACITY)
rough = node(u.MaterialExpressionConstant, -330, 480)
rough.set_editor_property('r', 0.11)
prop(rough, p.MP_ROUGHNESS)
glow = node(u.MaterialExpressionMultiply, -260, 60)
glow.set_editor_property('const_b', 0.13)
link(color, glow, 'A')
prop(glow, p.MP_EMISSIVE_COLOR)
lib.recompile_material(m)
assert u.EditorAssetLibrary.save_loaded_asset(m)
