"""Generate the high quality terrain master material in Unreal Editor."""
import unreal as u

lib = u.MaterialEditingLibrary
m = u.AssetToolsHelpers.get_asset_tools().create_asset(
    'M_ValeSurface', '/Game', u.Material, u.MaterialFactoryNew())
assert m

def node(kind, x, y):
    return lib.create_material_expression(m, kind, x, y)

def texture(name, y):
    n = node(u.MaterialExpressionTextureSampleParameter2D, -980, y)
    n.set_editor_property('parameter_name', name)
    n.set_editor_property('texture', u.load_asset('/Engine/EngineResources/WhiteSquareTexture'))
    return n

def link(a, b, port, output=''):
    assert lib.connect_material_expressions(a, output, b, port)

def prop(a, key, output=''):
    assert lib.connect_material_property(a, output, key)

p = u.MaterialProperty
albedo = texture('Atlas', -450)
detail = texture('Detail', 230)
tint = node(u.MaterialExpressionVertexColor, -980, -100)
base = node(u.MaterialExpressionMultiply, -570, -370)
link(albedo, base, 'A')
link(tint, base, 'B')
prop(base, p.MP_BASE_COLOR)
prop(albedo, p.MP_ROUGHNESS, 'A')
prop(detail, p.MP_METALLIC, 'A')
emission = node(u.MaterialExpressionMultiply, -320, -110)
link(base, emission, 'A')
link(tint, emission, 'B', 'A')
prop(emission, p.MP_EMISSIVE_COLOR)
twice = node(u.MaterialExpressionMultiply, -580, 260)
twice.set_editor_property('const_b', 2.0)
link(detail, twice, 'A')
offset = node(u.MaterialExpressionSubtract, -350, 260)
offset.set_editor_property('const_b', 1.0)
link(twice, offset, 'A')
normal = node(u.MaterialExpressionNormalize, -160, 260)
link(offset, normal, 'VectorInput')
prop(normal, p.MP_NORMAL)
lib.recompile_material(m)
assert u.EditorAssetLibrary.save_loaded_asset(m)
