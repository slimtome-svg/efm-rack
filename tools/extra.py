from pathlib import Path
from menu_spec import spec
settled={'AMB-1 1.3.2':(0,0,80,22),'grainpiano-1.4':(3,0,160,23),'monk-0.10':(166,1,239,20),'JIANT FM V10.8.42':(70,1,186,19),'polly-0.6.4':(155,143,239,157)}
def range_groups(name,seq):
 if name.startswith('mini-ju08'):
  return [ ['Pads','Strings','Brass','Keys','Leads','Bells','Effects','Bass'][i//8] for i in range(len(seq))]
 if name.startswith('FMini-1'):
  ranges=['Mixed','Leads','Leads','Bass','Pads','Brass','Plucks','Keys','Textures','Effects']
  return [ranges[(i%100)//10] for i in range(len(seq))]
 if name.startswith('OberVave'):
  groups={'Arps':[0,7,22,23,24,25,34,35,36,37,38],'Brass':[1,12,18,40,41],'Leads':[2,3,10,15,26,57,58,59],'Bass':[6,16,21,53,54,55,56],'Keys':[17,20,50,51,52,68,69],'Pads':[4,8,14,27,28,42,43,44,46,47,48],'Drums':[30,64,65,66,67],'Effects':[11,13,19,29,45,61,62,63],'Init':[31]+list(range(70,99))}
  return [next((g for g,v in groups.items() if i in v),'Other') for i in range(len(seq))]

flash={'GR!MM 2.0.2':(49,2,172,21),'coqui-1.1.2':(49,2,172,21),'Mutable Dreams 2.4':(0,216,187,239),'fm-kick-0.5.1':(73,0,219,23),'manifold-1.0.7':(2,2,120,21)}
