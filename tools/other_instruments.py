from additional_banks import browser,root
import re
k='after-images-3.1';s=(root/k/'app/dsp/voice.c').read_text().split('ENGINE_NAME[NUM_ENGINES] = {')[1].split('};')[0]
browser(k,[('Layer engine',n,i) for i,n in enumerate(re.findall(r'"([^"]+)"',s))],False)
k='omni-0.5';s=(root/k/'firmware/src/dsp/om_data.h').read_text().split('OM_RHYTHM[OM_NRHYTHM] = {')[1].split('};')[0]
browser(k,[('Rhythms',n,i) for i,n in enumerate(re.findall(r'\{"([^"]+)"',s))],False)
browser('fmlarynx-0.4.2',[('Vowels',s.upper(),i) for i,s in enumerate('ieaou')],False)
