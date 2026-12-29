"""Empty map for the main menu; ATCMenuController builds the scene."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ue_common import *
LES = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if EAL.does_asset_exist('/Game/Maps/MainMenu'):
    LES.load_level('/Game/Maps/MainMenu')
else:
    LES.new_level('/Game/Maps/MainMenu', False)
log('menu map saved', LES.save_current_level())
unreal.SystemLibrary.quit_editor()
