def register(add,basecmd):
    add('hera','firmware/src/hera_app.c','static void hera_step(void)\n{',
        '''if (slot<64) {j6_engine_set(J6_P_SOUND,slot); rack_kind=0;}
        else if(slot<164){j6_engine_set(J6_P_CHORD_SET,slot-64);rack_kind=1;}
        else {j6_engine_cmd(J6_CMD_PATTERN,slot-164);rack_kind=2;}ui.force=1;''')
    add('baile','source/firmware/src/kawa_ui.c','static void ui_input(void)\n{',
        '''if(PRESETS[slot].engine==E_FM && !fm_free(trk())) cur_trk=(uint8_t)fm_track();
        pre_cand=0xFF;preset_load(trk(),slot,1);''',['/usr/bin/python3','source/tools/build.py'])
    add('after-images','app/app.c','void app_frame(void)\n{',
        'int pg=ui.page;ui.page=PG_SOUND;knob_turn(0,slot-(int)set.cur.l[ui.sel].engine);ui.page=pg;',basecmd('app'))
    add('tribe','firmware/src/tribe/ui.c','static void input(void)\n{','ui.bank=slot/BANK_N;home_launch(slot%BANK_N);')
    add('omni','firmware/src/app/ui.c','    if ((e = plat_enc(EN_ALGO))','knob_set(P_RHYTHM,slot);')
    add('fmlarynx','app/app.c','void app_frame(void)\n{',
        'if(ui.rec_mode){set.step[ui.rec_step].flags=(set.step[ui.rec_step].flags & ~0x38u)|((slot+1)<<3);ui.tap_pending=0;ui.dirty=1;ui.t_change=plat_ms();}else{vowel_sel=slot;par.x=vowel_x[slot];par.y=vowel_y[slot];}',basecmd('app'))
    add('gabberkix','app/app.c','void app_frame(void)\n{','preset_load(slot);',basecmd('app'))
    add('mini-grain','firmware/src/gr_input.c','static void ui_input(void)\n{',
        'if(((ui.saved_mask>>slot)&1) && !preset_load(slot)){ui.slot=slot;ui_notice("Preset loaded");}')
    add('opn1','firmware/src/opn1.c','        turn = fm1_enc_take(ENC_PRESETS);',
        'if(slot_used(slot) && sel<PANEL_PSG){part_load(sel,slot);dirty=BANDS_ALL;}')
    add('Melodee','firmware/src/ui_input.c','static void ui_input(void)\n{',
        '''unsigned n=(unsigned)slot;
        for(unsigned e=0;e<NENGINES;e++)if(eng_ok(e) && e!=ENGI_MIDI){
        const engine_t *eng=ENGINES[e];if(n>=eng->npresets){n-=eng->npresets;continue;}
        if(TSEL<&trk[NPART]){engine_load_of(TSEL,e,n);ui.force=1;}break;}''',
        ['/usr/bin/python3','tools/build.py','--release','1.6.1'])
states={'tribe':'(dk_queued[ui.trk]!=0xff?dk_queued[ui.trk]:dk_clip[ui.trk])','after-images':'set.cur.l[ui.sel].engine','omni':'proj.par[P_RHYTHM]','fmlarynx':'(ui.rec_mode?(int)STEP_VOW(set.step[ui.rec_step].flags)-1:vowel_sel)','gabberkix':'preset_cur','mini-grain':'ui.slot','opn1':'(sel<PANEL_PSG?pt[sel].slot:255)','hera':'(rack_kind==0?j6_engine_get(J6_P_SOUND):rack_kind==1?64+j6_engine_get(J6_P_CHORD_SET):164+(j6_seq_queued(&j6e_seq)!=J6_NONE?j6_seq_queued(&j6e_seq):j6_seq_cur(&j6e_seq)))',
'baile':'prj.snd[trk()].preset','Melodee':'(TSEL->eng_req*256u+TSEL->preset)'}
