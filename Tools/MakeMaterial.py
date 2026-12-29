"""Run with Unreal's PythonScript commandlet on a blank project with -AllowCommandletRendering."""
import unreal as u
lib = u.MaterialEditingLibrary
m = u.AssetToolsHelpers.get_asset_tools().create_asset('M_Cedar', '/Game', u.Material, u.MaterialFactoryNew())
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
lib.recompile_material(m)
assert u.EditorAssetLibrary.save_loaded_asset(m)
