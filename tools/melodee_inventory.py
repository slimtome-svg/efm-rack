from pathlib import Path
import sys,ctypes as c,subprocess,json
name='Melodee 1.6.1';d=Path('variantbuild')/name/'build'
elf=next(e for e in d.glob('*.elf') if b'rack_catalog_name' in e.read_bytes())
syms=subprocess.check_output(['readelf','-sW',elf],text=True).splitlines()
def symbol(n):return int(next(s.split()[1] for s in syms if s.endswith(' '+n)),16)-0x1c00000
sys.argv=['',str(next(d.glob('*.fwsc')))]
exec(Path('navprobe/probe.py').read_text().split('step(68000);')[0].replace("glob.glob('/workspace/scratch/bb7ea51b82d3/base/**/libfm1rack*.so',recursive=True)[0]","'directbridge/target/release/libfm1rack.so'"))
f.fm_test_ram.argtypes=[P,c.POINTER(c.c_size_t)];f.fm_test_ram.restype=P
ln=c.c_size_t();ptr=f.fm_test_ram(h,c.byref(ln));req=c.c_uint.from_address(ptr+symbol('rack_catalog_request'));addr=ptr+symbol('rack_catalog_name')
step(100000)
rows=[];routes=[]
for slot in range(5000):
 req.value=slot+1
 for _ in range(200):
  step(100)
  if not req.value:break
 assert not req.value
 a=c.string_at(addr,64)
 if not a[0]:break
 def word(b):return b.split(b'\0')[0].decode('utf-8',errors='replace')
 rows.append((word(a[:20]),word(a[20:60]),slot));routes.append(256*a[60]+a[61])
assert len(rows)>280
Path('navigation/melodee_rows.json').write_text(json.dumps(rows))
Path('navigation/melodee_routes.json').write_text(json.dumps(routes))
print('Melodee inventory',len(rows),sorted({r[0] for r in rows}))
