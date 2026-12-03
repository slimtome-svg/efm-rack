"""Query the running firmware for names, then independently read back the active track."""
import ctypes as C, sys, json,random
from pathlib import Path
name=sys.argv[1]
f=C.CDLL(str(Path('hostbridge/target/release/libfm1rack.so').resolve()))
P=C.c_void_p; byte=C.c_ubyte
for sym,rt,types in [('open',P,[P,C.c_size_t,P,C.c_size_t,C.c_uint]),('usb',None,[P]),('step',C.c_int,[P,C.POINTER(P)]),('tx',C.c_size_t,[P,P,C.c_size_t]),('editor_names',None,[P,byte]),('editor_dump',None,[P]),('editor_preset',None,[P,byte,byte])]:
 fn=getattr(f,'fm_'+sym);fn.restype=rt;fn.argtypes=types
b=(Path('package/FM1Rack/Firmwares')/(name+'.fwsc')).read_bytes()
h=f.fm_open(b,len(b),None,0,240);out=P();buf=(byte*4096)()
def step(n):
 for _ in range(n):assert f.fm_step(h,C.byref(out))>=0
def respond(cmd):
 step(4500)
 packets=[]
 while (n:=f.fm_tx(h,buf,len(buf))):
  a=bytes(buf[:n])
  if a.startswith(bytes([240,125,70,76,cmd])):packets.append(a)
 return packets
step(68000);f.fm_usb(h);step(50000)
names={}
for fam in range(20):
 f.fm_editor_names(h,fam)
 for a in respond(10):
  print(fam,a[:110],flush=True)
  count=a[6]
  if count:
   rest=a[7:-1].split(b'\0')
   if len(rest)<count:
    raise RuntimeError('Unexpected name encoding')
   names[fam]=[v.decode('ascii','replace').strip() for v in rest[:count]]
(Path('navigation')/(name+'.names')).write_text(json.dumps(names,indent=2))
active=[(family,i) for family,sounds in names.items() for i in range(len(sounds))]
random.Random(713).shuffle(active)
verified={}
for fam,idx in active:
 f.fm_editor_preset(h,fam,idx)
 ack=respond(8)
 f.fm_editor_dump(h)
 dump=respond(4)
 assert ack and dump,(fam,idx,'no reply')
 selected=tuple(dump[-1][5:7]);assert tuple(ack[-1][5:7])==selected
 if selected==(fam,idx):verified.setdefault(fam,{})[idx]=names[fam][idx]
 else:print('alias',fam,idx,selected,flush=True)
(Path('navigation')/(name+'.routes')).write_text(json.dumps(verified,sort_keys=True,indent=2))
print('PASS',sum(map(len,verified.values())),'confirmed selections',flush=True)
