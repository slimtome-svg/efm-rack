"""Identify persistent patch/sequence indices via independent target orders, then watch all recalls."""
import ctypes as c,sys,random
from pathlib import Path
name=sys.argv[1];base=int(sys.argv[2]);count=int(sys.argv[3]);sys.argv=['',str(Path('package/FM1Rack/Firmwares')/(name+'.fwsc'))]
exec(Path('navprobe/probe.py').read_text().split('step(68000);')[0].replace("glob.glob('/workspace/scratch/bb7ea51b82d3/base/**/libfm1rack*.so',recursive=True)[0]","'directbridge/target/release/libfm1rack.so'"))
f.fm_byte.argtypes=[P,c.c_ubyte];f.fm_test_ram.restype=P;f.fm_test_ram.argtypes=[P,c.POINTER(c.c_size_t)]
ln=c.c_size_t();ptr=f.fm_test_ram(h,c.byref(ln));ram=np.ctypeslib.as_array((c.c_ubyte*ln.value).from_address(ptr))
step(68000)
def select(i):
 if name.startswith('sidou'):
  for byte in [0xb0,0,0,0xb0,32,0]:f.fm_byte(h,byte)
 for b in [0xc0,i+base]:f.fm_byte(h,b)
match=None;rand=random.Random(2026)
for k in range(3):
 seq=list(range(count));rand.shuffle(seq)
 for i in seq:
  select(i);step(1200)
  for byte in [0xb0, 119, (87+k)%128]:f.fm_byte(h,byte)
  step(500)
  # Ignore UART request traces and uncached stack or circular-buffer data.
  m=ram==i
  match=m.copy() if match is None else match&m
inds=np.flatnonzero(match);assert len(inds),(name,base,'did not observe every recall')
last=i;seq=list(range(count));rand.shuffle(seq)
for i in seq:
 select(i)
 for _ in range(30):
  step(50)
  ok=(ram[inds]==i)|(ram[inds]==last);inds=inds[ok]
 assert len(inds) and all(ram[inds]==i)
 last=i
print('PASS',name,base,count,'indices',*[hex(i) for i in inds[:16]])
