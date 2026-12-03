from pathlib import Path
import csv,json,subprocess,concurrent.futures,re
counts=json.loads(Path('navigation/counts.json').read_text())
repos={Path(r['Package']).stem:(r['Author repository'],r['Release']) for r in csv.DictReader(open('package/FM1Rack/Added-engine-sources.csv'))}
meta=Path('src/engine_info.hpp').read_text()
def audit(name):
 line=next(l for l in meta.splitlines() if '"'+name+'"' in l);strings=re.findall(r'"([^"]*)"',line)
 repo,tag=repos.get(name,(strings[-2].split('github.com/')[-1],'v'+strings[6]))
 out=Path('navigation/native-docs')/name;out.parent.mkdir(exist_ok=True)
 for t in [tag,'v'+tag.lstrip('vV'),tag.lstrip('vV'),'main']:
  res=subprocess.run(['curl','-fsSL','--max-time','25',f'https://raw.githubusercontent.com/{repo}/{t}/README.md'],capture_output=True)
  if res.returncode==0:
   out.write_bytes(res.stdout)
   print(name,repo,t,flush=True);return
 print(name,'no README',repo,tag,flush=True)
with concurrent.futures.ThreadPoolExecutor(8) as pool:list(pool.map(audit,(n for n,c in counts.items() if not c)))
