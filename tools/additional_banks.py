"""Build browser rows from each engine's factory tables."""
from pathlib import Path
import json,re
root=Path('upstreams')
def browser(name,rows,retain=True):
    p=Path('src/native_data.inc');lines=p.read_text().splitlines()
    i=next(i for i,l in enumerate(lines) if '"'+name+'"' in l)
    old=lines[i];prefix,old=old.split(',{{',1)
    tail=re.search(r',\{\d+,\d+,\d+,\d+\},"',old).start()
    prior='{'+old[:tail-1]
    groups={}
    for category,label,num in rows:groups.setdefault(category,[]).append('{'+json.dumps(label,ensure_ascii=False)+','+str(num)+',3}')
    if ',3}' in prior:prior=''
    gs=['{'+json.dumps(k,ensure_ascii=False)+',{'+','.join(v)+'}}' for k,v in groups.items()]
    if retain and prior:gs.append(prior)
    lines[i]=prefix+',{'+','.join(gs)+'}'+old[tail:]
    p.write_text('\n'.join(lines)+'\n')
    c=Path('navigation/counts.json');counts=json.loads(c.read_text());counts[name]=len(rows);c.write_text(json.dumps(counts,indent=2)+'\n')
def compile_banks():
    k='hera-1.1';p=root/k/'firmware/src/j6'
    snd=re.findall(r'^\s*\{"([^"]+)",\s*\{', (p/'j6_synth_sounds.c').read_text(), re.M)
    rows=[('Pads Strings Brass Keys Bass Leads Plucks Effects'.split()[i//8],s,i) for i,s in enumerate(snd)]
    assert len(rows)==64
    txt=(p/'j6_chord_tables.h').read_text()
    genres=re.findall(r'/\* (.*?) \*/',txt.split('j6c_genre_off[J6C_TAB_GENRES] = {')[1].split('};')[0])
    indices=list(map(int,re.findall(r'\d+',txt.split('j6c_genre_idx[J6C_TAB_SETS] = {')[1].split('};')[0])))
    assert len(indices)==100
    rows += [('Chord sets',f'{i+1:02} {genres[g]}',64+i) for i,g in enumerate(indices)]
    rows += [('Patterns',f'Pattern {i//8+1}-{i%8+1}',164+i) for i in range(64)]
    browser(k,rows,False)
    k='baile-0.3';txt=(root/k/'source/firmware/src/kawa_data.c').read_text().split('PRESETS[] = {')[1].split('};')[0]
    rows=[(group.title(),name,i) for i,(name,group) in enumerate(re.findall(r'\{\{"[^"]*", "([^"]*)", "[^"]*"\}, E_(\w+)',txt))]
    assert len(rows)>40
    browser(k,rows)
if __name__=='__main__':compile_banks()
