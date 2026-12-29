"""Shared helpers for the Unreal-side asset pipeline (runs inside the editor's Python)."""
import unreal, os, sys
ROOT = os.path.abspath(os.path.join(unreal.Paths.project_dir()))
ART = os.path.join(ROOT, 'SourceArt')
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()


def log(*a):
    unreal.log('TCPY ' + ' '.join(str(x) for x in a))


def ensure_asset(path, cls, factory):
    """Load or create an asset at /Game/... path."""
    if EAL.does_asset_exist(path):
        return EAL.load_asset(path)
    d, n = path.rsplit('/', 1)
    return AT.create_asset(n, d, cls, factory)


def import_files(tasks):
    """tasks: list of (file, dest_dir, dest_name, options). Returns imported object paths."""
    out = []
    ts = []
    for f, d, n, opt in tasks:
        t = unreal.AssetImportTask()
        t.filename, t.destination_path, t.destination_name = f, d, n
        t.automated, t.replace_existing, t.save = True, True, False
        if opt is not None:
            t.options = opt
        ts.append(t)
    AT.import_asset_tasks(ts)
    for t in ts:
        out.append(list(t.imported_object_paths))
    return out


def newer(src, asset_path):
    """True when the source file changed since this asset was last imported (stamp kept in metadata)."""
    if not EAL.does_asset_exist(asset_path):
        return True
    a = EAL.load_asset(asset_path)
    return EAL.get_metadata_tag(a, 'tc_stamp') != stamp(src)


def stamp(src):
    st = os.stat(src)
    return f'{int(st.st_mtime)}_{st.st_size}'


def mark(asset_path, src):
    a = EAL.load_asset(asset_path)
    if a:
        EAL.set_metadata_tag(a, 'tc_stamp', stamp(src))


class Graph:
    """Tiny material-graph builder. Texture sampling uses real nodes (Nanite needs their derivatives); maths lives in Custom HLSL."""

    def __init__(self, path, usage=(), **props):
        self.m = ensure_asset(path, unreal.Material, unreal.MaterialFactoryNew())
        MEL.delete_all_material_expressions(self.m)
        for k, v in props.items():
            self.m.set_editor_property(k, v)
        for u in usage:
            self.m.set_editor_property('used_with_' + u, True)
        self.x, self.y = -1800, 0

    def node(self, cls, **props):
        self.y += 140
        if self.y > 2600:
            self.y, self.x = 0, self.x + 320
        n = MEL.create_material_expression(self.m, cls, self.x, self.y)
        for k, v in props.items():
            n.set_editor_property(k, v)
        return n

    def scalar(self, name, v, group='Main'):
        return self.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=v, group=group)

    def vector(self, name, v, group='Main'):
        return self.node(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(*v), group=group)

    def const(self, v):
        return self.node(unreal.MaterialExpressionConstant, r=v)

    def tex(self, name, path, uv=None, kind='color', shared=True):
        t = EAL.load_asset(path)
        st = {'color': unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, 'normal': unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, 'masks': unreal.MaterialSamplerType.SAMPLERTYPE_MASKS,
              'linear': unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR}[kind]
        n = self.node(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name=name, texture=t, sampler_type=st, group='Textures')
        if shared:
            n.set_editor_property('sampler_source', unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
        if uv is not None:
            self.link(uv, n, 'UVs')
        return n

    def custom(self, code, inputs, out='float3', desc='tc'):
        types = {'float1': unreal.CustomMaterialOutputType.CMOT_FLOAT1, 'float2': unreal.CustomMaterialOutputType.CMOT_FLOAT2, 'float3': unreal.CustomMaterialOutputType.CMOT_FLOAT3, 'float4': unreal.CustomMaterialOutputType.CMOT_FLOAT4}
        n = self.node(unreal.MaterialExpressionCustom, code=code, output_type=types[out], description=desc)
        arr = []
        for k in inputs:
            c = unreal.CustomInput()
            c.set_editor_property('input_name', k)
            arr.append(c)
        n.set_editor_property('inputs', arr)
        for k, v in inputs.items():
            src, pin = v if isinstance(v, tuple) else (v, '')
            if not MEL.connect_material_expressions(src, pin, n, k):
                unreal.log_error(f'TCPY link failed {self.m.get_name()} {k} <- {src.get_name()}.{pin}')
        return n

    def link(self, a, b, pin_b='', pin_a=''):
        if isinstance(a, tuple):
            a, pin_a = a
        if not MEL.connect_material_expressions(a, pin_a, b, pin_b):
            unreal.log_error(f'TCPY link failed {self.m.get_name()} {a.get_name()}.{pin_a} -> {b.get_name()}.{pin_b}')

    def out(self, prop, a, pin=''):
        if isinstance(a, tuple):
            a, pin = a
        p = getattr(unreal.MaterialProperty, 'MP_' + prop)
        if not MEL.connect_material_property(a, pin, p):
            unreal.log_error(f'TCPY output failed {self.m.get_name()} {prop}')

    def done(self):
        log('FINAL', self.m.get_name())
        MEL.recompile_material(self.m)
        EAL.save_loaded_asset(self.m, False)
        log('BUILT', self.m.get_name())
        return self.m


def instance(path, parent, scalars=None, vectors=None, textures=None):
    mi = ensure_asset(path, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mi.set_editor_property('parent', parent)
    for k, v in (scalars or {}).items():
        MEL.set_material_instance_scalar_parameter_value(mi, k, v)
    for k, v in (vectors or {}).items():
        MEL.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(*(tuple(v) + (1,))[:4]))
    for k, v in (textures or {}).items():
        MEL.set_material_instance_texture_parameter_value(mi, k, EAL.load_asset(v))
    MEL.update_material_instance(mi)
    EAL.save_loaded_asset(mi, False)
    return mi
