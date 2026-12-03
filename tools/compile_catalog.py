from pathlib import Path
import sys,re,json,collections,hashlib
import numpy as np
from PIL import Image,ImageDraw
sys.path.insert(0,'navprobe')
from banks import regions
from extra import settled,spec,range_groups,flash
from groups import get_groups
from labels import families
P=Path('package/FM1Rack'); assets=P/'res'/'browse';assets.mkdir(exist_ok=True)
quote=lambda s:json.dumps(s,ensure_ascii=False)
def stamp(buf):
 h=2166136261
 for v in buf:h=((h^int(v))*16777619)&0xffffffff
 return h
display_names=json.loads(Path('navigation/display_names.json').read_text())
entries=[];counts={}
for line in Path('navigation/routes.txt').read_text().splitlines():
 prefix,*cols=line.split('|');fw,=[p for p in (P/'Firmwares').glob('*.fwsc') if p.stem.startswith(prefix)]
 name=fw.stem; routes=[]
 for col in cols:
  group,ops=col.split(':');items=[]
  for op in ops.split(','):
   label,cmd=op.rsplit(' ',1);k=int(cmd[1:])
   if cmd[0]=='#':
    for direction,arrow in [(-1,'Previous'),(1,'Next')]:
     items.append((arrow+' '+label[:1].lower()+label[1:],k,direction))
   else:items.append((label,k,2 if cmd[0]=='!' else 0))
  routes.append((group,items))
 folder=Path('navprobe/banks')/name;indexed=[];rect=(0,0,0,0)
 menuMode=0;confirm=-1
 if name in settled:
  folder=Path('navprobe/settledbanks')/name;regions[name]=settled[name];menuMode=4 if name.startswith(('monk','polly')) else 0
 if name in flash:
  folder=Path('navprobe/flashes')/name;regions[name]=flash[name];menuMode=4
 if name in spec:
  folder=Path('navprobe/menubanks')/name;regions[name]=spec[name][:4];confirm=spec[name][4];menuMode=2 if name.startswith('atek') else (3 if name.startswith('adrift') else 1)
 if folder.is_dir() and all((folder/f'end{v}.txt').exists() for v in (1,-1)):
  def seq(v):
   n,end=(folder/f'end{v}.txt').read_text().split();a=[np.load(folder/f'{v}_{i}.npy') for i in range(int(n))]
   return a,[hashlib.sha256(x.tobytes()).hexdigest() for x in a],end
  a,forward,e=seq(1);b,back,r=seq(-1)
  # Only complete wraparound banks or banks with a confirmed first and last detent.
  circular=forward[0]==e and back[0]==r and forward[1:]==list(reversed(back[1:]))
  linear=len(back)==1 and forward[-1]==e and r==forward[0]
  if forward[-1]==e and back[-1]==r and len(set(forward)&set(back))==1:
   a=b[:0:-1]+a;linear=True
  if (linear or circular) and len(a)>1:
   rect=regions[name];x,y,ex,ey=rect
   if name.startswith('Mutable Dreams'):
    a=[ar[10:,:] for ar in a];rect=(x,y+10,ex,ey);x,y,ex,ey=rect
   if all(ar.shape==(ey-y,ex-x) for ar in a) and len({stamp(ar.flat) for ar in a})==len(a):
    # Trim uniform borders from the native name graphics as a bank, retaining spelling and numbers.
    imgs=[]
    for ar in a:
     if name.startswith('cord-'): ar=ar[:26]
     if name.startswith('Skiff'): ar=ar[4:19,:72]
     if name.startswith('Clipper'): ar=ar[12:]
     if name.startswith('OberVave'): ar=ar[:,45:]
     bg=collections.Counter(ar.flat).most_common(1)[0][0]
     mask=np.array(ar!=bg,dtype='uint8')*255
     imgs.append(Image.fromarray(mask))
    boxes=[im.getbbox() for im in imgs];boxes=[b for b in boxes if b]
    l=min(b[0] for b in boxes);t=min(b[1] for b in boxes);w=max(b[2] for b in boxes)-l;h=max(b[3] for b in boxes)-t
    ncol=8;nrow=(len(a)+7)//8
    atlas=Image.new('RGBA',(ncol*w,nrow*h));file=f'{stamp(fw.read_bytes()):08x}.png'
    for i,im in enumerate(imgs):
     cut=im.crop((l,t,l+w,t+h));tile=Image.new('RGBA',cut.size,(191,236,235,255));tile.putalpha(cut);atlas.paste(tile,(i%8*w,i//8*h))
    atlas.save(assets/file);indexed=[stamp(ar.flat) for ar in a]
 if indexed:
  familykey=next((k for k in families if name.startswith(k)),None)
  if familykey:
   sigs,ix=get_groups(folder);labels=families[familykey].split();assert len(labels)==len(sigs)
   by=[labels[i] for i in ix]
  elif range_groups(name,a):by=range_groups(name,a)
  elif name.startswith('fm1-amy'):by=['Bank A' if i<64 else 'Bank B' for i in range(len(a))]
  else:by=[routes[0][0]]*len(a)
  direct=[(g,[(display_names[name][i] if name in display_names else '',i,3) for i,cat in enumerate(by) if cat==g and (not name.startswith('adrift') or 1<=i<=24)]) for g in dict.fromkeys(by)]
  if name == 'atek303-1.4':
   # User-facing order 01..32 while keeping the existing rotated recall IDs.
   for _, items in direct:
    items.sort(key=lambda item: item[1] or 32)
  routes=[v for v in direct if v[1]]+[('Browse',routes[0][1])]+routes[1:]
 groups=[]
 for g,ii in routes:
  groups.append('{'+quote(g)+',{'+','.join('{'+quote(l)+','+str(k)+','+str(v)+'}' for l,k,v in ii)+'}}')
 cat=routes[0][0]
 if indexed:
  atlasdata=f'{quote(file)},{w},{h},{str(circular).lower()}'
 else:atlasdata='"",0,0,false'
 entries.append('{'+f'{stamp(fw.read_bytes())}u,{len(fw.read_bytes())},'+quote(name)+',{'+','.join(groups)+'},{'+','.join(map(str,rect))+'},'+atlasdata+f',{menuMode},{confirm},'+ '{'+','.join(f'{n}u' for n in indexed)+'}}')
 counts[name]=len(indexed)
assert len(entries)==45
Path('src/native_data.inc').write_text(',\n'.join(entries)+'\n')
Path('navigation/counts.json').write_text(json.dumps(counts,indent=2))
print('Indexed',sum(bool(n) for n in counts.values()),'banks;',sum(counts.values()),'destinations;',counts)
