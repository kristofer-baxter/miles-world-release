"""Run with Unreal's PythonScript commandlet on a blank project with -AllowCommandletRendering."""
import unreal as u
lib = u.MaterialEditingLibrary
m = u.AssetToolsHelpers.get_asset_tools().create_asset('M_FortSight', '/Game', u.Material, u.MaterialFactoryNew())
assert m
m.set_editor_property("blend_mode", u.BlendMode.BLEND_TRANSLUCENT)
m.set_editor_property("translucency_lighting_mode", u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
def node(kind, x, y):
    return lib.create_material_expression(m, kind, x, y)
atlas = node(u.MaterialExpressionTextureSampleParameter2D, -640, -150)
atlas.set_editor_property('parameter_name', 'Atlas')
atlas.set_editor_property('texture', u.load_asset('/Engine/EngineResources/WhiteSquareTexture'))
color = node(u.MaterialExpressionVertexColor, -640, 160)
mul = node(u.MaterialExpressionMultiply, -220, 0)
assert lib.connect_material_expressions(atlas, '', mul, 'A')
assert lib.connect_material_expressions(color, '', mul, 'B')
assert lib.connect_material_property(mul, '', u.MaterialProperty.MP_BASE_COLOR)
glow = node(u.MaterialExpressionMultiply, 20, 280)
lib.connect_material_expressions(mul, '', glow, 'A')
lib.connect_material_expressions(color, 'A', glow, 'B')
assert lib.connect_material_property(glow, '', u.MaterialProperty.MP_EMISSIVE_COLOR)
rough = node(u.MaterialExpressionScalarParameter, 20, -200)
rough.set_editor_property('parameter_name', 'Roughness')
rough.set_editor_property('default_value', 0.88)
assert lib.connect_material_property(rough, '', u.MaterialProperty.MP_ROUGHNESS)
# Fade the center of nearby defenses, keeping the voxel edges legible.
screen = node(u.MaterialExpressionScreenPosition, -980, 600)
depth = node(u.MaterialExpressionPixelDepth, -980, 820)
uv = node(u.MaterialExpressionTextureCoordinate, -980, 1020)
focus = node(u.MaterialExpressionScalarParameter, -980, 1190)
focus.set_editor_property("parameter_name", "Focus")
focus.set_editor_property("default_value", 1.0)
alpha = node(u.MaterialExpressionCustom, -540, 680)
alpha.set_editor_property("description", "Fort sightline")
alpha.set_editor_property("output_type", u.CustomMaterialOutputType.CMOT_FLOAT1)
sources = dict(Viewport=screen, DistanceCm=depth, AtlasUV=uv, Focus=focus)
pins = []
for key in sources:
    pin = u.CustomInput()
    pin.set_editor_property("input_name", key)
    pins.append(pin)
alpha.set_editor_property("inputs", pins)
for key, source in sources.items():
    assert lib.connect_material_expressions(source, "", alpha, key)
alpha.set_editor_property("code", """
float2 q = (Viewport.xy - 0.5) * float2(1.55,1.0);
float center = 1.0 - smoothstep(0.13,0.48,length(q));
float close = 1.0 - smoothstep(55.0,155.0,DistanceCm);
float fade = max(close,center * (1.0-smoothstep(320.0,650.0,DistanceCm)) * Focus);
float2 border = abs(frac(AtlasUV.xy * 8.0)-0.5);
float rim = smoothstep(0.461,0.488,max(border.x,border.y));
return lerp(1.0,0.24 + 0.40 * rim,fade);
""")
assert lib.connect_material_property(alpha, "", u.MaterialProperty.MP_OPACITY)
lib.recompile_material(m)
assert u.EditorAssetLibrary.save_loaded_asset(m)
