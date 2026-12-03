from pathlib import Path
import subprocess,io,json,re
from PIL import Image,ImageDraw
import numpy as np
allnames={}
for n in ['FMini-1','OberVave','mini-ju08','fm106','fm1-amy','tekstuur']:
 folder=next(Path('navprobe/banks').glob(n+'*'));a=sorted(folder.glob('1_*.npy'),key=lambda p:int(p.stem.split('_')[1]));labels=[]
 for i in range(0,len(a),20):
  im=Image.new('L',(1100,120*min(20,len(a)-i)),255)
  for j,p in enumerate(a[i:i+20]):
   ar=np.load(p)
   if n=='OberVave':ar=ar[:,45:]
   bg=np.bincount(ar.flatten()).argmax(); mask=(ar!=bg).astype('uint8')*255; tile=Image.fromarray(mask)
   if tile.getbbox():
    tile=tile.crop(tile.getbbox());tile=tile.resize((tile.width*4,tile.height*4),Image.Resampling.NEAREST);im.paste(Image.eval(tile,lambda v:255-v),(15,j*120+int((120-tile.height)/2)))
  buf=io.BytesIO();im.save(buf,'PNG')
  o=subprocess.run(['tesseract','stdin','stdout','--psm','6','tsv'],input=buf.getvalue(),stdout=subprocess.PIPE,stderr=subprocess.DEVNULL).stdout.decode();lines=[[] for _ in a[i:i+20]]
  for row in o.splitlines()[1:]:
   t=row.split('\t')
   if t[0]=='5' and len(t)>11:lines[min(len(lines)-1,(int(t[7])+int(t[9])//2)//120)].append(t[11])
  labels+=[' '.join(line) for line in lines]
 allnames[folder.name]=labels
Path('navigation/ocr.json').write_text(json.dumps(allnames))
