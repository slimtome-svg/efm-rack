"""Build host-only variants using a UI-thread mailbox and each engine's own load routine."""
from pathlib import Path
import json,re,subprocess,shutil,os,concurrent.futures
root=Path.cwd();src=root/'upstreams';work=root/'variantbuild';work.mkdir(exist_ok=True)
counts=json.load(open('navigation/counts.json'));names=json.load(open('navigation/display_names.json'))
base=root/'timhost/base/tools/build.py'
toolroot=Path('/workspace/scratch/71043a8f5ba8/tim/build')
env=dict(os.environ,JIELI_TOOLCHAIN=str(toolroot/'jieli-linux-toolchains-20260730.1'),AC79_SDK=str(toolroot/'sdk'),PYTHON='/usr/bin/python3')
spec={}
def add(key,path,marker,body,cmd=None):
 key=next(k for k in counts if k.startswith(key));spec[key]=(path,marker,body,cmd or ['/usr/bin/python3','tools/build.py'])
def basecmd(app):return ['/usr/bin/python3',str(base),app]
add('monk','firmware/src/app/ui.c','    if ((e = plat_enc(EN_PRESET))','set_character(slot);')
add('fumi','firmware/src/app/ui.c','    if ((e = sel_step(EN_PRESET))','knob_set(P_VOICE, slot);')
add('X0X','firmware/src/app/ui.c','    if ((e = enc(EN_PRESET))','seq_chain(&seq,0,0); if(part_view()) seq_cue_part(&seq,ui.part,slot); else seq_cue(&seq,slot); ui.pbank=slot/16;')
add('AMB','app/ui.c','    if ((e = plat_enc(EN_PRESET))','set_piece(slot);ui.turn_t=plat_ms();',basecmd('app'))
add('grainpiano','app.c','    if ((e = plat_enc(EN_PRESET))','preset_step(slot-(int)set.preset);',basecmd('.'))
add('manifold','app.c','    if (e[EN_PRESET])','set.style=(slot+2)%NUM_STYLES;set_dirty=1;ui.roll_pend=1;ui.roll_t=plat_ms();app_say("Style",STYLE_N[set.style]);',basecmd('.'))
add('polly','app/ui.c','    if ((e = ev[EN_PRESET])','loop_pick(slot);',basecmd('app'))
add('atek','atek303/app/app.c','void app_frame(void)\n{','ui.list=1;preset_load_now((slot+31)%32);',basecmd('atek303/app'))
for prefix in ['freitakt','hortator']:
 add(prefix,'firmware/src/ui_input.c','static void ui_input(void)\n{','if(preset_load(TSEL,slot)>=0){ ui.pr.pv=0;ui.force=1; }')
for prefix,fname in [('GR!MM','grimm'),('coqui','coqui')]:
 add(prefix,'firmware/src/'+fname+'.c','        if ((d = enc_take(ENC_PRESETS))','''for(unsigned cat=0;cat<NCAT;cat++) {
 unsigned len=cat_len(cat);for(unsigned pos=0;pos<len;pos++){
 const uint8_t *rec=cat_item(cat,pos);char label[24];
 if(!rec)continue;
 snd_rec_name(rec,label);
 const char *s=rack_labels[slot];int j=0;
 while(s[j] && label[j] && ((s[j]|32)==(label[j]|32)))j++;
 if(s[j] || label[j])continue;
 undo_take(UK_SND|sel,-1);snd_apply(rec,sel);brw_cat[sel]=cat;brw_pos[sel]=pos;trk_nm[sel][0]=0;hd_say(label);cat=NCAT;break;
 }}''')
add('cord','firmware/src/cf_ui.c','    if ((d = panel_enc(EN_PRESET))','cf_snd_load_index(CF_PART_CHORD,(slot+4)%157); if(cs.env_link)cf_env_follow();ui_snd_heard(CF_PART_CHORD);cf_pop(POP_SOUND_CHORD,1200);')
add('clatter','ui/pocket_panel.c','\tif (in->encoders[POCKET_ENC_PRESETS])','kit_browse(panel,slot-panel->kit);',['make','firmware'])
add('fm-kick','kick/app.c','void app_frame(void)\n{','char t[16];int n=(slot+9)%18;pat_sound(P(),n);pre_name(n,t);app_say("KICK",t);changed();',basecmd('kick'))
add('bgirl','felucca/firmware/src/ui_input.c','static void ui_input(void)\n{','uint32_t patch;uint32_t engine=preset_all_at((slot+87)%90,&patch);if(engine<NENGINES){ if(engine!=TSEL->eng_req)select_engine(engine);apply_preset(patch);preset_hinted(); }',['/usr/bin/python3','felucca/tools/build.py'])
add('fm1-amy','firmware/src/app/ui_amy.c','    if ((d = plat_enc(EN_PRESET))','amy_patch(slot);', ['/usr/bin/python3','tools/build.py','--release','0.1.0'])
families = ('Skiff','Felucca','JIANT','dungeon','bgirl','Clipper','SLOOP')
def bank_routes(k):
 fp=next(l.split('u,')[0][1:] for l in Path('src/native_data.inc').read_text().splitlines() if '"'+k+'"' in l)
 row=next(l for l in Path('src/editor_routes.inc').read_text().splitlines() if l.startswith('{'+fp+'u,'))
 return re.findall(r'\{(\d+),(\d+)\}',row)
for prefix in families:
 key=next(k for k in counts if k.startswith(prefix))
 if prefix in ('Clipper','SLOOP'):
  body='uint32_t patch;uint32_t engine=base_at((slot+'+str(45 if prefix=='Clipper' else 0)+')%'+str(counts[key])+',&patch);'
 elif prefix=='bgirl':
  body='uint32_t patch;uint32_t engine=preset_all_at((slot+87)%90,&patch);'
 else:
  routes=bank_routes(key);counts[key]=len(routes)
  body='static const unsigned char route[][2]={'+','.join('{'+e+','+n+'}' for e,n in routes)+'};uint32_t engine=route[slot][0],patch=route[slot][1];'
 body+='if(engine<NENGINES){ if(engine!=TSEL->eng_req)rack_engine_sound(TSEL,engine,patch);else apply_preset_to(TSEL,patch);ui.force=1; }'
 if prefix=='bgirl':add(prefix,'felucca/firmware/src/ui_input.c','static void ui_input(void)\n{',body,['/usr/bin/python3','felucca/tools/build.py'])
 else:add(prefix,'firmware/src/ui_input.c','static void ui_input(void)\n{',body)
from additional_variants import register, states
register(add,basecmd)
def build(k):
 d=work/k;path,marker,body,cmd=spec[k]
 if not d.exists():shutil.copytree(src/k,d,ignore=shutil.ignore_patterns('.git','*.fwsc','*.wasm','*.zip','build'))
 if k.startswith('fm-kick'):cmd=['/usr/bin/python3','tools/build.py','kick']
 if k.startswith('manifold'):cmd=['/usr/bin/python3',str(work/'manifold-base/tools/build.py'),'.']
 if k.startswith(families):
  from atomic_family import prepare
  sub=Path('felucca') if k.startswith('bgirl') else Path('.')
  prepare(d/sub,src/k/sub)
 runenv=dict(env)
 if k.startswith('fm1-amy'):runenv.update(X0X_AMY='1',AMY_DIR=str(work/'amy-source'))
 if k.startswith('bgirl'):runenv['BGIRL_HARDWARE_ASSETS']='1'
 if k.startswith(('freitakt','hortator')):runenv['DRUM_PACKAGE']='1'
 p=d/path;s=(src/k/path).read_text()
 # File scope declaration with firmware-initialized readiness sentinel.
 dec='static volatile unsigned rack_factory_request;\n'
 state = next((v for pre,v in [('AMB','proj.piece'),('grainpiano','set.preset'),('freitakt','preset_of(TSEL)'),('hortator','preset_of(TSEL)')] if k.startswith(pre)),None)
 if k.startswith(('JIANT','Skiff','Felucca','dungeon')):state='(TSEL->eng_req*256u+TSEL->preset)'
 state=next((val for pre,val in states.items() if k.startswith(pre)),state)
 if k.startswith('hera'):dec+='static unsigned rack_kind;\n'
 if state:dec+='static volatile unsigned rack_factory_active;\n'
 if 'rack_labels' in body:dec+='static const char *const rack_labels[] = {'+','.join(json.dumps(n) for n in names[k])+'};\n'
 assert s.count(marker)==1,(k,marker,s.count(marker))
 hook='''\n    { unsigned request=rack_factory_request;
      if(request!=0x5241434bu){ rack_factory_request=0x5241434bu;
        if(request && request<=COUNT){int slot=(int)request-1; BODY}
      }
    }\n'''.replace('COUNT',str(counts[k])).replace('BODY',body)
 if k.startswith('Melodee'):
  dec+='static volatile unsigned rack_catalog_request;static volatile char rack_catalog_name[64];\n'
  hook+='''{ unsigned rq=rack_catalog_request;if(rq){unsigned n=rq-1,e; rack_catalog_name[0]=0;
    for(e=0;e<NENGINES;e++)if(eng_ok(e)&&e!=ENGI_MIDI){const engine_t *eng=ENGINES[e];if(n>=eng->npresets){n-=eng->npresets;continue;}
    str_cpy((char*)rack_catalog_name,eng->name,20);str_cpy((char*)rack_catalog_name+20,eng_preset(eng,n)->name,40);
    rack_catalog_name[60]=e;rack_catalog_name[61]=n;break;}rack_catalog_request=0;}}\n'''
 if k.startswith(('mini-grain','gabberkix','opn1','Melodee')):
  dec+='static volatile unsigned rack_slot_context;\n'
  expr=next(expr for pre,expr in [('mini-grain','ui.saved_mask'),('gabberkix','presets.used'),('opn1','sel<PANEL_PSG'),('Melodee','TSEL<&trk[NPART]')] if k.startswith(pre))
  hook+='rack_slot_context=(unsigned)('+expr+');\n'
 if state:hook+=('if(j6e_s.cmd_r==j6e_s.cmd_w) ' if k.startswith('hera') else '')+'    rack_factory_active = (unsigned)('+state+')+1;\n'
 p.write_text(dec+s.replace(marker,marker+hook if marker.endswith('{') else hook+marker))
 with (work/(k+'.log')).open('w') as log:
  if k.startswith('bgirl'):
   subprocess.run(['/usr/bin/python3','tools/generate.py'],cwd=d,env=runenv,stdout=log,stderr=log,check=True)
  result=subprocess.run(cmd,cwd=d,env=runenv,stdout=log,stderr=log)
 print(k,result.returncode,flush=True)
if __name__=='__main__':
 import sys
 with concurrent.futures.ThreadPoolExecutor(4) as ex:list(ex.map(build,sys.argv[1:] or spec))
