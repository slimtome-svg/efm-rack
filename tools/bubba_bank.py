"""Route a requested factory voice through exactly one audio-thread command."""
from pathlib import Path
import json,re,subprocess
from additional_banks import browser
name='bubba-machine-0.10.0-beta';d=Path('variantbuild')/name;src=Path('upstreams')/name
def replace(file,old,new):
 p=d/'core'/file;s=(src/'core'/file).read_text();assert old in s;p.write_text(s.replace(old,new))
def source(file):return (src/'core'/file).read_text()
p=source('bm_params.c')
def table(s,mark):return s.split(mark)[1].split('};')[0]
def names(mark):return re.findall(r'^\s*\{"([^"]+)"',table(p,mark),re.M)
banks={0:names('bm_kits[BM_KITS_N] = {'),2:names('bm_ac_presets[BM_AC_PRESETS] = {'),4:re.findall(r'"([^"]+)"',table(source('gen/bm_fm_rom.c'),'bm_fm_names[BM_FM_PATCHES][9] = {'))}
rom=source('gen/bm_snap_rom.c')
for blob in re.findall(r'static const uint8_t s\d+\[\d+\] = \{(.*?)\};',rom,re.S):
 data=bytes(map(int,re.findall(r'\d+',blob)))
 if data[4] in (3,5,6):banks.setdefault(data[4],[]).append(data[12:24].split(b'\0')[0].decode().strip())
labels=['BR-8 kits','','BB-303','B-MINI','BX-7','BITTAL','BUNO-6']
rows=[];routes=[]
for e,names_ in sorted(banks.items()):
 for i,s in enumerate(names_):rows.append((labels[e],s,len(rows)));routes.append(256*e+i)
assert all(banks[e] for e in (0,2,3,4,5,6))
browser(name,rows,False)
Path('navigation/bubba_routes.json').write_text(json.dumps(routes))
patt=source('bm_pattern.c').replace('static void machine_put(bm_pattern *p, int track, int engine)','static void machine_sound(bm_pattern *p, int track, int engine, int preset)').replace('t->source = 0;\n    memset(p->prm','t->source = preset;\n    memset(p->prm').replace('bm_preset_apply(p, track, 0);','bm_preset_apply(p, track, preset);').replace('void bm_track_set_engine(bm_pattern *p, int track, int engine)','static void machine_put(bm_pattern *p,int t,int e){ machine_sound(p,t,e,0); }\nvoid bm_track_set_sound(bm_pattern *p, int track, int engine,int preset)').replace('machine_put(p, track, engine);','machine_sound(p, track, engine,preset);')
patt+='\nvoid bm_track_set_engine(bm_pattern *p,int t,int e){bm_track_set_sound(p,t,e,0);}\n'
(d/'core/bm_pattern.c').write_text(patt)
p=d/'core/bm_pattern.h';p.write_text(source(p.name)+'\nvoid bm_track_set_sound(bm_pattern *p,int t,int e,int preset);\n')
replace('bm_audio.c','bm_track_set_engine(c->pat, k->a, k->b);','bm_track_set_sound(c->pat,k->a,k->b,k->c);')
mark='void bm_app_tick(bm_app *a, uint32_t now)\n{'
hook='''
static volatile unsigned rack_factory_request;
static volatile unsigned rack_factory_active;
'''+mark+'''
    static unsigned target;
    static const unsigned short routes[] = {ROUTES};
    unsigned rq=rack_factory_request;
    if(rq!=0x5241434bu){
        rack_factory_request=0x5241434bu;
        if(rq && rq<=sizeof(routes)/sizeof(routes[0])){
            unsigned route=routes[rq-1],eng=route>>8,patch=route&255;
            int t=eng==ENG_DRUM?0:app_machine_track(a,eng);
            if(t<0){
                t=a->track>=BM_TR_TRACKS?a->track:BM_TR_TRACKS;
                if(bm_engine_heavy(eng) && bm_heavy_count(&a->pat,t)>=BM_HEAVY_MAX)
                    for(int k=BM_TR_TRACKS;k<BM_TRACKS;k++)if(bm_engine_heavy(a->pat.trk[k].engine)){t=k;break;}
            }
            int change=a->pat.trk[t].engine!=eng;
            if(change)app_push(a,CMD_ENGINE,t,eng,patch);
            else app_push(a,CMD_PRESET,t,patch,0);
            app_edited(a); a->track=t;target=t;
        }
    }
    if(a->cmdq.r==a->cmdq.w) rack_factory_active=256u*a->pat.trk[target].engine+a->pat.trk[target].source+1;
'''.replace('ROUTES',','.join(map(str,routes)))
replace('bm_app.c',mark,hook)
print('Bubba factory',[(labels[e],len(a)) for e,a in banks.items()])
