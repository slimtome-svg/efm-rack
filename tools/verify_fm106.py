import sys
sys.argv=['','fm106']
exec(open('navigation/editor_inventory.py').read().split('step(68000);f.fm_usb')[0])
f.fm_juno106_slot.argtypes=[P,C.c_uint16];step(68000);f.fm_usb(h);step(50000)
ids=list(range(130));random.Random(667).shuffle(ids);names={}
for id in ids:
 f.fm_juno106_slot(h,id);step(3300)
 got=None;display=None
 while (n:=f.fm_tx(h,buf,len(buf))):
  a=bytes(buf[:n])
  if a[:3]==b'\xf0\x41\x30':got=((a[3]>>4)-1)*65+a[4]
  if a[:3]==b'\xf0\x41\x33':display=a[6:-1].decode('ascii')
 if got!=id:print('FAIL',id,got,display,flush=True);sys.exit(1)
 names[id]=display
print('PASS',len(ids),'targets returned by FM106',flush=True)
Path('navigation/fm106.slots').write_text(json.dumps(dict(sorted(names.items())),indent=2))
