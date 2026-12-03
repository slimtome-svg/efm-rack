import sys,ctypes as c, numpy as np,os
from pathlib import Path
engine='clatter-pocket-1.0.0-4d661dae'
sys.argv=['',engine]
exec(Path('lettering/cursors.py').read_text().split('step(68000);turn(1)')[0])
step(68000)
f.fm_test_region.argtypes=[P,c.c_uint8,c.POINTER(c.c_size_t)];f.fm_test_region.restype=P
regions=[]
for region in range(3):
 addr=f.fm_test_region(h,region,c.byref(length));regions.append(np.ctypeslib.as_array((c.c_uint8*length.value).from_address(addr)))
# Observe the board scanner's single detent counter; it is cleared once consumed.
for rid,a in enumerate(regions):
 a0=a.copy();possible=set()
 pid=os.fork()
 if pid:os.waitpid(pid,0);continue
 f.fm_enc(h,6,1)
 for t in range(950):
  step(1); changed=np.flatnonzero((a==1)&(a0==0))
  possible.update(changed.tolist())
  if observe()==1:break
 print('region',rid,'count',len(possible),t,flush=True)
 # Discard values which did not change back to idle; try direct signed deltas.
 step(2800)
 for key in sorted(possible):
  if a[key]!=0:continue
  child=os.fork()
  if not child:
   a[key]=4;step(2200)
   if observe()==5:
    print('candidate',rid,hex(key),flush=True)
    a[key]=3;step(2200)
    if observe()==8:print('FOUND',rid,hex(key),flush=True)
   os._exit(0)
  os.waitpid(child,0)
 os._exit(0)
