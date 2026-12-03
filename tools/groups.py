from pathlib import Path
from PIL import Image,ImageDraw
import numpy as np
def signature(name,a):
 if name.startswith('Skiff'): mask=(a[17:32,:60]<3000)
 elif name.startswith('SLOOP'):mask=(a&31)>((a>>11)+3)
 elif name.startswith('Clipper'):mask=a[12:24,17:42]!=a[-1,0]
 elif name.startswith('dungeon'):mask=a[6:16,20:44]!=a[-1,0]
 elif name.startswith(('Clipper','Felucca','bgirl','dungeon')):mask=(a[7:21,:16]!=a[-1,0])
 else:return None
 ys,xs=np.nonzero(mask)
 if len(xs):mask=mask[ys.min():ys.max()+1,xs.min():xs.max()+1]
 return (mask.shape,mask.tobytes())
def get_groups(p):
 result={};slots=[]
 for f in sorted(p.glob('1_*.npy'),key=lambda x:int(x.stem.split('_')[1])):
  a=np.load(f);key=signature(p.name,a)
  if key not in result:result[key]=len(result),a
  slots.append(result[key][0])
 return result,slots
if __name__=='__main__':
 for name in ['Skiff','SLOOP','Clipper','Felucca','dungeon','bgirl']:
  p=next(Path('navprobe/banks').glob(name+'*'));r,slots=get_groups(p);print(name,len(r));n=min(len(r),65);im=Image.new('RGB',(4*220,((n+3)//4)*48));d=ImageDraw.Draw(im)
  for i,a in list(r.values())[:n]:
   x=i%4*220;y=i//4*48;rgb=np.stack([(a>>11)*8,((a>>5)&63)*4,(a&31)*8],-1).astype('uint8');im.paste(Image.fromarray(rgb),(x+25,y));d.text((x,y),str(i),fill='white')
  im.save('/tmp/cluster'+name+'.png')
