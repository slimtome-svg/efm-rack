from pathlib import Path
from PIL import Image,ImageDraw
import numpy as np,hashlib
paths=sorted(Path('navprobe/banks').iterdir());im=Image.new('RGB',(700,42*len(paths)));d=ImageDraw.Draw(im)
for j,p in enumerate(paths):
 lens=[]
 for k in [1,-1]:
  a=list(p.glob(str(k)+'_*.npy'));end=p/f'end{k}.txt'
  if end.exists(): 
   data=end.read_text().split();repeated=next((f.stem for f in a if hashlib.sha256(np.load(f).tobytes()).hexdigest()==data[1]),None)
   lens.append((k,len(a),repeated))
 print(p.name,lens); d.text((0,j*42),p.name,fill='white')
 for i,n in enumerate([0,1,2]):
  f=p/f'1_{n}.npy'
  if f.exists():
   a=np.load(f);rgb=np.stack([(a>>11)*8,((a>>5)&63)*4,(a&31)*8],-1).astype('uint8');im.paste(Image.fromarray(rgb),(160+175*i,j*42))
im.save('/tmp/navbankdetails.png')
