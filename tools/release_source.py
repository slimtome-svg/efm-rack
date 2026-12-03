from pathlib import Path
import io,os,re,json,zipfile,subprocess,shutil,csv,difflib
pkg=Path('package/FM1Rack')
p=pkg/'plugin.json';m=json.loads(p.read_text());m['version']='2.1.13';p.write_text(json.dumps(m,indent=2)+'\n')
p=pkg/'README.md';s=p.read_text().replace('2.1.11','2.1.13');start=s.index('## Other engines');end=s.index('## Note Hold')
s=s[:start]+'''## Presets on the other engines

Open Controls → Presets. Choose a category on the left, then click the item on the right. Category clicks change the list on screen. A patch click recalls that sound directly. Drum kits, scenes, rhythms, songs, breaks and clips use the engine's own names. Engines that time pattern changes to the next musical boundary keep that timing. Scroll each column independently.

On Baile, the FM track category addresses its single FM voice. On Bubba Machine, choose a machine's bank to load a sound on its track. On Melodee, select one of the four synth parts to load a synth sound. OPN-1, GABBERKIX and Mini-Grain show which user slots are empty. In Chipbox, open the native project browser, highlight a project, then choose Open project. Maku exposes macros for its focused part.

The original 50 hardware packages are in Firmwares. Rack uses version-matched host builds internally for engines that need a direct recall command. Source.zip contains the Rack and emulator bridge sources, host changes and credits.

'''+s[end:];p.write_text(s)
out=pkg/'Source.zip'
def exclude(p):return any(k.startswith('.') or k in {'build','target','__pycache__','node_modules'} for k in p.parts)
with zipfile.ZipFile(out,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=7) as z:
 def addtree(d,to):
  d=Path(d)
  for f in sorted(d.rglob('*')):
   r=f.relative_to(d)
   if f.is_file() and not exclude(r):z.write(f,str(Path(to)/r))
 addtree('src','src');addtree('hostbridge/src','bridge/src');addtree('hostbridge/vendor','bridge/vendor')
 for n in ('Cargo.toml','Cargo.lock'):z.write(Path('hostbridge')/n,'bridge/'+n)
 for n in ('plugin.json','LICENSE','Emulator-LICENSE','Added-engine-sources.csv','README.md'):z.write(pkg/n,n)
 make='''RACK_DIR ?= ../Rack-SDK
SOURCES += src/module.cpp
DISTRIBUTABLES += res Firmwares README.md LICENSE Added-engine-sources.csv
BRIDGE := bridge/target/release/libfm1rack.a
LDFLAGS += $(BRIDGE)
include $(RACK_DIR)/plugin.mk
$(TARGET): $(BRIDGE)
$(BRIDGE): $(wildcard bridge/src/*.rs) bridge/Cargo.toml
\tcargo build --release --manifest-path bridge/Cargo.toml
'''
 z.writestr('Makefile',make)
 z.writestr('BUILD.md','Place this source beside the installed Firmwares and res directories. Run make RACK_DIR=/absolute/path/to/Rack-SDK on an Apple silicon Mac with Rust and the Rack SDK development dependencies. The Rack SDK links the rebuilt module against the bundled emulator bridge.\n\nEach host patch is relative to its engine source tree. The package catalog and engine_info.hpp identify upstream releases and their authors. Tim Cox’s four app sources are included. Host adaptations are for the Rack emulator.\n')
 for f in Path('navigation').glob('*.py'):
  z.write(f,'tools/'+f.name)
 for f in Path('navigation').glob('*.cpp'):z.write(f,'tests/'+f.name)
 for n in ('counts.json','display_names.json','melodee_routes.json','melodee_rows.json','bubba_routes.json'):z.write(Path('navigation')/n,'tools/'+n)
 for fn,base in [('protector','base'),('prism','legacy'),('nebula','legacy'),('wave-eight','legacy')]:
  addtree(Path('timhost')/base/fn,'firmware/'+fn)
 for base in ('base','legacy'):
  d=Path('timhost')/base
  for n in ('LICENSE','LICENSING.md','CREDITS.md'):
   if (d/n).is_file():z.write(d/n,'firmware/fm1-base-'+base+'/'+n)
  if (d/'LICENSES').is_dir():addtree(d/'LICENSES','firmware/fm1-base-'+base+'/LICENSES')
 for fw in sorted((pkg/'res/host').glob('*.fwsc')):
  name=fw.stem;d=Path('variantbuild')/name;orig=Path('upstreams')/name
  if not orig.exists():continue
  patch=''
  for file in sorted(orig.rglob('*')):
   r=file.relative_to(orig)
   if not file.is_file() or exclude(r):continue
   modified=d/r
   if len(r.parts)<=2 and (file.name.upper().startswith(('LICENS','COPYING','NOTICE','CREDITS')) or 'LICENSES' in r.parts):
    z.write(file,str(Path('notices')/name/r))
   if file.suffix not in ('.c','.h','.cpp','.py','.ld','.S') or not modified.is_file():continue
   a=file.read_bytes();b=modified.read_bytes()
   if a!=b:patch+=''.join(difflib.unified_diff(a.decode(errors='replace').splitlines(True),b.decode(errors='replace').splitlines(True),'a/'+str(r),'b/'+str(r)))
  if patch:z.writestr('firmware/patches/'+name+'.patch',patch)
print(out,out.stat().st_size)
