import json,re
from pathlib import Path
def q(s):return json.dumps(s)
p=Path('src/native_data.inc');lines=p.read_text().splitlines();routes=Path('src/editor_routes.inc')
def groups(mapping):return ','.join('{'+q(f)+',{'+','.join('{'+q(n)+','+str(i)+',3}' for i,n in entries)+'}}' for f,entries in mapping.items())
for i,l in enumerate(lines):
 if '"JIANT FM V10.8.42"' in l:
  found=json.loads(Path('navigation/JIANT FM V10.8.42.routes').read_text())
  families={10:'Drum kits',0:'Analog',2:'Phase',12:'FM6',5:'Voice',14:'Animal',3:'Math',7:'Wheel',11:'West',8:'String',13:'Additive',15:'Input'}
  dest={};r=[]
  for fam,title in families.items():
   dest[title]=[]
   for idx,name in sorted(found[str(fam)].items(),key=lambda x:int(x[0])):
    dest[title].append((len(r),name));r.append('{%d,%s}'%(fam,idx))
  lines[i]=l[:l.index(',{{')+2]+groups(dest)+l[l.index(',{"Browse"'):]
  rt=routes.read_text();rt=re.sub(r',?\n?\{1335198298u,.*?(?=\n|$)','',rt).strip().rstrip(',')
  routes.write_text(rt+',\n{1335198298u,{'+','.join(r)+'}}\n')
 if '"Mutable Dreams 2.4"' in l:
  b=Path('upstreams/Mutable Dreams 2.4/app/dsp/preset_bank.inc').read_text()
  fam=re.search(r'biome_families\[\]=\{(.*?)\}',b)[1]
  names=re.findall('"([^"]+)"',fam)
  scenes=re.findall(r'^\{(\d+),[^{}]+\},\s*//\s*([^\n]+)',b.split('biome_bank[MD_BIOMES]=')[1],re.M)
  assert len(scenes)==300
  dest={}
  for idx,(f,n) in enumerate(scenes):dest.setdefault(names[int(f)].title(),[]).append((idx,n.strip()))
  lines[i]=l[:l.index(',{{')+2]+groups(dest)+l[l.index(',{"Browse"'):]
p.write_text('\n'.join(lines)+'\n')
