"""Read the selected program reported by each firmware's own native state."""
import ctypes as c,sys,subprocess,random
from pathlib import Path
name=sys.argv[1]
elf=next(e for e in (Path('variantbuild')/name).rglob('*.elf') if b'rack_factory_active' in e.read_bytes())
syms=subprocess.check_output(['readelf','-sW',elf],text=True).splitlines()
def symbol(name):return int(next(s.split()[1] for s in syms if s.endswith(' '+name)),16)-0x1c00000
request=symbol('rack_factory_request');active=symbol('rack_factory_active')
sys.argv=['',str(Path('package/FM1Rack/res/host')/(name+'.fwsc'))]
exec(Path('navprobe/probe.py').read_text().split('step(68000);')[0].replace("glob.glob('/workspace/scratch/bb7ea51b82d3/base/**/libfm1rack*.so',recursive=True)[0]","'directbridge/target/release/libfm1rack.so'"))
f.fm_test_ram.argtypes=[P,c.POINTER(c.c_size_t)];f.fm_test_ram.restype=P
ln=c.c_size_t();ptr=f.fm_test_ram(h,c.byref(ln));req=c.c_uint.from_address(ptr+request);read=c.c_uint.from_address(ptr+active)
step(110000 if name.startswith("bubba") else 68000)
import json
import re
route=None
if name.startswith(('Skiff','JIANT','Felucca','dungeon')):
 fp=next(l.split('u,')[0][1:] for l in Path('src/native_data.inc').read_text().splitlines() if '"'+name+'"' in l)
 route=[256*int(e)+int(n) for e,n in re.findall(r'\{(\d+),(\d+)\}',next(l for l in Path('src/editor_routes.inc').read_text().splitlines() if l.startswith('{'+fp+'u,')))]
if name.startswith('bubba'):route=json.loads(Path('navigation/bubba_routes.json').read_text())
if name.startswith('Melodee'):route=json.loads(Path('navigation/melodee_routes.json').read_text())
targets=list(range(len(route) if route else json.load(open('navigation/counts.json'))[name]));random.Random(2026).shuffle(targets)
last=read.value
for slot in targets:
 assert req.value==0x5241434b
 expected=1+(route[slot] if route else slot)
 req.value=slot+1
 for i in range(2200 if name.startswith("bubba") else 120):
  step(50);v=read.value
  assert v in (last,expected),(slot,v,last)
  if v==expected and req.value==0x5241434b:break
 assert v==expected,(slot,v,last)
 last=v
print('PASS',name,len(targets),'firmware selected program')
