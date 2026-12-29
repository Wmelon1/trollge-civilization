"""Imports sounds (looping where needed) and menu icons, and creates the empty main menu map."""
import glob, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ue_common import *
AT = unreal.AssetToolsHelpers.get_asset_tools()
loops = set(open(os.path.join(ART, 'Audio', 'loops.txt')).read().split())


def bring(files, dst):
    tasks = []
    for f in files:
        name = os.path.splitext(os.path.basename(f))[0]
        if not newer(f, f'{dst}/{name}') and os.environ.get('TC_FORCE') != '1':
            continue
        t = unreal.AssetImportTask()
        t.set_editor_property('filename', f)
        t.set_editor_property('destination_path', dst)
        t.set_editor_property('automated', True)
        t.set_editor_property('replace_existing', True)
        t.set_editor_property('save', False)
        tasks.append(t)
    if tasks:
        AT.import_asset_tasks(tasks)
    out = []
    for t in tasks:
        f = t.get_editor_property('filename')
        name = os.path.splitext(os.path.basename(f))[0]
        a = EAL.load_asset(f'{dst}/{name}')
        if a:
            mark(f'{dst}/{name}', f)
            out.append((name, a))
        else:
            unreal.log_error('TCPY failed ' + name)
    return out


n = 0
for name, a in bring(sorted(glob.glob(os.path.join(ART, 'Audio', '*.wav'))), '/Game/Audio'):
    a.set_editor_property('looping', name[2:] in loops)
    if name.startswith(('S_Music', 'S_Amb', 'S_Jukebox', 'S_Rain', 'S_Wind')):
        a.set_editor_property('loading_behavior', unreal.SoundWaveLoadingBehavior.RETAIN_ON_LOAD if hasattr(unreal, 'SoundWaveLoadingBehavior') else a.get_editor_property('loading_behavior'))
    EAL.save_loaded_asset(a, False)
    n += 1
log('sounds', n)
n = 0
for name, a in bring(sorted(glob.glob(os.path.join(ART, 'Icons', 'I_*.png'))), '/Game/UI/Icons'):
    a.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    a.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_FROM_TEXTURE_GROUP)
    a.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_UI)
    a.set_editor_property('srgb', True)
    EAL.save_loaded_asset(a, False)
    n += 1
log('icons', n)
