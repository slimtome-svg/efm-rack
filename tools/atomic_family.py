"""Re-use the firmware's interrupt-guarded family switch with the clicked sound."""
from pathlib import Path
import re
def prepare(d,src):
 p=d/'firmware/src/ui.c';original=(src/'firmware/src/ui.c').read_text()
 m=re.search(r'^(?P<prefix>(?:UI_SMALL )?static (?:int|void)) set_engine_of\(track_t \*t, uint32_t ei\)\n\{.*?\n\}',original,re.M|re.S)
 assert m
 old=m.group();fun=old.replace('set_engine_of(track_t *t, uint32_t ei)','rack_engine_sound(track_t *t, uint32_t ei, uint32_t patch)')
 if 'apply_preset_to(t, 0);' in fun:fun=fun.replace('apply_preset_to(t, 0);','apply_preset_to(t, patch);')
 else:
  assert 'uint32_t i, pi = 0;' in fun
  fun=fun.replace('uint32_t i, pi = 0;','uint32_t i, pi = patch;')
 wrapper=m['prefix']+' set_engine_of(track_t *t, uint32_t ei)\n{\n    '+('return ' if m['prefix'].endswith('int') else '')+'rack_engine_sound(t, ei, 0);\n}'
 # Keep hardware family selection and editor calls on their original default.
 p.write_text(original.replace(old,fun+'\n'+wrapper))
