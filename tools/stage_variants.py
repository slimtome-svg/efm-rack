"""Register exact host builds. Derive mailbox addresses from the linked firmware."""
from pathlib import Path
import json, subprocess, shutil
root=Path('variantbuild')
counts=json.loads(Path('navigation/counts.json').read_text())
counts["JIANT FM V10.8.42"] = sum(len(v) for v in json.loads(Path('navigation/JIANT FM V10.8.42.routes').read_text()).values())
out=Path('package/FM1Rack/res/host')
routes=[]
access=[]
profiles=[]
for d in sorted(root.iterdir()):
    if not d.is_dir() or d.name not in counts: continue
    for fw in d.rglob('*.fwsc'):
        elf=next((p for p in fw.parent.glob('*.elf') if 'rack_factory_request' in subprocess.check_output(['readelf','-sW',p],text=True)),None)
        if not elf:continue
        symbols=subprocess.check_output(['readelf','-sW',elf],text=True).splitlines()
        addr=int(next(l.split()[1] for l in symbols if l.endswith(' rack_factory_request')),16)-0x1c00000
        assert 0<=addr<0x40000
        dest=out/(d.name+'.fwsc')
        shutil.copyfile(fw,dest)
        h=2166136261
        for b in dest.read_bytes():h=(h^b)*16777619&0xffffffff
        if any(l.endswith(' rack_slot_context') for l in symbols):
            ctx=int(next(l.split()[1] for l in symbols if l.endswith(' rack_slot_context')),16)-0x1c00000
            if d.name.startswith('opn1'):
                sym=next(l.split() for l in symbols if l.endswith(' lib') and 'OBJECT' in l)
                opn=int(sym[1],16)-0x1c00000;stride=int(sym[2],0)//128
                body=f'if ram.read32({ctx})==0 {{ return 3; }} let index={opn}+slot*{stride}; if ram.read8(index)==0 {{return 2;}} for (i,x) in out.iter_mut().take(11).enumerate() {{*x=ram.read8(index+i as u32);}} 1'
            elif d.name.startswith('Melodee'):body=f'if ram.read32({ctx})==0 {{3}} else {{0}}'
            else:body=f'if ram.read32({ctx}) & (1<<slot) !=0 {{1}} else {{2}}'
            access.append(f'    Some(({addr}, {counts[d.name]})) if slot<{counts[d.name]} => {{ {body} }},')
        routes.append(f'        (0x{h:08x}, {dest.stat().st_size}) => Some(({addr:#x}, {counts[d.name]})),')
        line=next(l for l in Path('src/native_data.inc').read_text().splitlines() if '"'+d.name+'"' in l)
        profiles.append(line.split('u,')[0]+'u, '+json.dumps(dest.name)+'},')
        break
p=Path('hostbridge/src/tim.rs')
src=p.read_text().split('        // Engine-specific host builds')[0].split('        _ => None')[0]
p.write_text(src+'        // Engine-specific host builds\n'+'\n'.join(routes)+'\n        _ => None,\n    }\n}\n')
Path('src/host_profiles.inc').write_text('\n'.join(profiles)+'\n')
Path('hostbridge/src/slot_access.rs').write_text('match e.factory_mailbox {\n'+'\n'.join(access)+'\n    _ => 0,\n}\n')
print(len(routes),'host variants staged')
