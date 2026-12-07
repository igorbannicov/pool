# Creates /Game/Materials (M_Surface, M_Ball, M_Felt, M_Wood) and imports Textures/. Run headless with -run=pythonscript.
import os

import unreal

lib = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def new_material(name):
    path = "/Game/Materials/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    mat = tools.create_asset(name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("used_with_nanite", True)   # the imported table meshes use Nanite
    return mat


def param(mat, cls, name, default):
    node = lib.create_material_expression(mat, cls, -600, 0)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", default)
    return node


def finish(mat, color_node, color_output):
    rough = param(mat, unreal.MaterialExpressionScalarParameter, "Roughness", 0.5)
    lib.connect_material_property(color_node, color_output, unreal.MaterialProperty.MP_BASE_COLOR)
    lib.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    lib.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)


white = unreal.LinearColor(1, 1, 1, 1)

surface = new_material("M_Surface")
metallic = param(surface, unreal.MaterialExpressionScalarParameter, "Metallic", 0.0)
lib.connect_material_property(metallic, "", unreal.MaterialProperty.MP_METALLIC)
finish(surface, param(surface, unreal.MaterialExpressionVectorParameter, "Color", white), "")

task = unreal.AssetImportTask()
task.filename = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Textures", "T_Numbers.png"))
task.destination_path = "/Game/Textures"
task.automated = True
task.replace_existing = True
task.save = True
tools.import_asset_tasks([task])

ball = new_material("M_Ball")
color = param(ball, unreal.MaterialExpressionVectorParameter, "Color", white)
stripe = param(ball, unreal.MaterialExpressionScalarParameter, "Stripe", 0.0)
number = param(ball, unreal.MaterialExpressionScalarParameter, "Number", 0.0)
position = lib.create_material_expression(ball, unreal.MaterialExpressionLocalPosition, -600, 200)
atlas = lib.create_material_expression(ball, unreal.MaterialExpressionTextureObject, -600, 300)
atlas.set_editor_property("texture", unreal.load_asset("/Game/Textures/T_Numbers"))
custom = lib.create_material_expression(ball, unreal.MaterialExpressionCustom, -300, 0)
inputs = []
for name in ("Color", "Stripe", "Number", "P", "Atlas"):
    pin = unreal.CustomInput()
    pin.set_editor_property("input_name", name)
    inputs.append(pin)
custom.set_editor_property("inputs", inputs)
custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
# The engine sphere has radius 50. Object balls carry their number on two sides,
# the cue ball has six red dots so its spin can be seen.
custom.set_editor_property("code", """
float3 N = normalize(P);
float3 Ivory = float3(0.82, 0.79, 0.66);
float2 Face = float2(-N.y * (N.x < 0 ? -1.0 : 1.0), -N.z);
float2 Cell = float2(fmod(Number, 4.0), floor(Number / 4.0));
float2 UV = (Cell + saturate(Face / 0.84 + 0.5)) / 4.0;
float Digit = Texture2DSampleLevel(Atlas, AtlasSampler, UV, 1.0).r;
if (Number < -0.5) return Color;
if (Number < 0.5)
{
    float3 A = abs(N);
    return max(A.x, max(A.y, A.z)) > 0.985 ? float3(0.55, 0.01, 0.01) : Color;
}
if (abs(N.x) > 0 && length(Face) < 0.42) return lerp(Ivory, float3(0.01, 0.01, 0.01), Digit);
if (Stripe > 0.5 && abs(N.z) > 0.55) return Ivory;
return Color;
""")
for node_, pin in ((color, "Color"), (stripe, "Stripe"), (number, "Number"), (position, "P"), (atlas, "Atlas")):
    assert lib.connect_material_expressions(node_, "", custom, pin), pin
finish(ball, custom, "")

# Metal and paint share M_Surface; M_Glow is for lamp bulbs and shade linings.
glow = new_material("M_Glow")
glow.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
tint = param(glow, unreal.MaterialExpressionVectorParameter, "Color", white)
lib.connect_material_property(tint, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
lib.recompile_material(glow)
unreal.EditorAssetLibrary.save_loaded_asset(glow)


def textures(prefix):
    folder = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Textures")
    result = {}
    for kind, srgb, compression in (("Color", True, unreal.TextureCompressionSettings.TC_DEFAULT),
                                    ("NormalDX", False, unreal.TextureCompressionSettings.TC_NORMALMAP),
                                    ("Roughness", False, unreal.TextureCompressionSettings.TC_MASKS)):
        task = unreal.AssetImportTask()
        task.filename = os.path.abspath(os.path.join(folder, "%s_%s.jpg" % (prefix, kind)))
        task.destination_path = "/Game/Textures"
        task.automated = True
        task.replace_existing = True
        tools.import_asset_tasks([task])
        texture = unreal.load_asset("/Game/Textures/%s_%s" % (prefix, kind))
        texture.set_editor_property("srgb", srgb)
        texture.set_editor_property("compression_settings", compression)
        unreal.EditorAssetLibrary.save_loaded_asset(texture)
        result[kind] = texture
    return result


def link(a, out, b, pin):
    assert lib.connect_material_expressions(a, out, b, pin), pin


def node(mat, cls, **props):
    n = lib.create_material_expression(mat, cls, -400, 0)
    for key, value in props.items():
        n.set_editor_property(key, value)
    return n


def multiply(mat, a, a_out, b, b_out):
    n = node(mat, unreal.MaterialExpressionMultiply)
    link(a, a_out, n, "A")
    link(b, b_out, n, "B")
    return n


def textured(name, prefix, size, brightness, specular):
    """size: metres covered by one repeat. brightness scales the colour map before the Color tint."""
    maps = textures(prefix)
    mat = new_material(name)
    coords = node(mat, unreal.MaterialExpressionTextureCoordinate, u_tiling=1 / size, v_tiling=1 / size)
    samples = {}
    for kind, sampler in (("Color", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR),
                          ("NormalDX", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL),
                          ("Roughness", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)):
        samples[kind] = node(mat, unreal.MaterialExpressionTextureSample, texture=maps[kind], sampler_type=sampler)
        link(coords, "", samples[kind], "UVs")
    tint = param(mat, unreal.MaterialExpressionVectorParameter, "Color", white)
    scale = node(mat, unreal.MaterialExpressionConstant, r=brightness)
    color = multiply(mat, multiply(mat, samples["Color"], "RGB", tint, ""), "", scale, "")
    rough = param(mat, unreal.MaterialExpressionScalarParameter, "Roughness", 0.5)
    half = node(mat, unreal.MaterialExpressionAdd, const_b=0.5)
    link(samples["Roughness"], "R", half, "A")
    spec = node(mat, unreal.MaterialExpressionConstant, r=specular)
    lib.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    lib.connect_material_property(multiply(mat, rough, "", half, ""), "", unreal.MaterialProperty.MP_ROUGHNESS)
    lib.connect_material_property(samples["NormalDX"], "RGB", unreal.MaterialProperty.MP_NORMAL)
    lib.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
    lib.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)


# The felt map is grey with a linear mean of 0.114, so 1 / 0.114 keeps the tint as the cloth colour.
textured("M_Felt", "T_Felt", 0.25, 8.7, 0.15)
textured("M_Wood", "T_Wood", 0.9, 1.0, 0.5)
textured("M_Floor", "T_Floor", 1.6, 0.55, 0.4)
textured("M_Brick", "T_Brick", 1.8, 0.8, 0.2)
