"""Exercise empty and populated user banks in disposable guest sessions."""
from pathlib import Path
import sys,ctypes as c,random,subprocess
name=sys.argv[1];prefix=Path('navigation/verify_state.py').read_text().split('step(110000')[0]
exec(prefix)
step(85000);ctx=c.c_uint.from_address(ptr+symbol('rack_slot_context'))
def key(k,down):
 f.fm_key(h,k,down);step(1800)
def tap(k):key(k,1);key(k,0)
def recall(n):
 req.value=n+1
 for _ in range(600):
  step(25)
  if req.value==0x5241434b:return
 raise AssertionError('mailbox not consumed')
def slot(n):return c.c_ubyte.from_address(ptr+symbol('lib')+65*n)
opn=name.startswith('opn')
if opn:
 assert ctx.value==1 and all(slot(i).value==0 for i in range(128))
else:assert ctx.value==0,(name,ctx.value)
start=read.value;recall(7);assert read.value==start
if name.startswith('mini-'):
 tap(9)
 for i in range(16):
  if i:f.fm_enc(h,6,1);step(2000)
  tap(9)
  assert ctx.value & (1<<i),(i,ctx.value)
elif opn:
 # Install distinct named entries in the disposable RAM library: this is the same
 # patch_t array filled by the hardware MIDI librarian. Begin with the native init voice.
 sz=65;program=c.string_at(ptr+symbol('pt'),sz)
 for i in range(128):
  raw=bytearray(program);raw[:12]=('User %03d'%i).encode().ljust(12,b'\0');raw[13]=i%8
  c.memmove(ptr+symbol('lib')+i*sz,bytes(raw),sz)
else:
 white=[0,2,4,6,7,9,11,12,14,16,18,19,21,23,24,26]
 key(9,1)
 for i,k in enumerate(white):
  tap(14+k);assert ctx.value & (1<<i),(i,ctx.value)
 key(9,0)
targets=list(range(128 if opn else 16));random.Random(42).shuffle(targets)
for i in targets:
 before=read.value;recall(i)
 for _ in range(1250):
  step(40)
  assert read.value in (before,i+1),(i,read.value,before)
  if read.value==i+1:break
 assert read.value==i+1,(i,read.value)
 if opn:assert b'User %03d'%i in c.string_at(ptr+symbol('pt'),1224)
print('PASS',name,'empty slot ignored;',len(targets),'populated slots recalled')
