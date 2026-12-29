"""Everything the rope gun needs, in one editor start: materials, meshes, sounds, icon."""
import os
H = os.path.dirname(os.path.abspath(__file__))
os.environ['TC_CAT'] = 'Weapons'
for s in ('step2d_rope', 'step3_meshes', 'step7_audio_icons'):
    exec(compile(open(os.path.join(H, s + '.py'), encoding='utf-8').read(), s, 'exec'), {'__file__': os.path.join(H, s + '.py'), '__name__': '__main__'})
