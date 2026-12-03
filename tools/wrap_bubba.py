from pathlib import Path
import sys
d=Path('variantbuild/bubba-machine-0.10.0-beta')
sys.path.insert(0,str(d/'tools/fm1'));import fwsc
p=fwsc.Paquete((Path('package/FM1Rack/Firmwares')/(d.name+'.fwsc')).read_bytes())
f=fwsc.Flash(p.flash());app=(d/'build/fm1/app.bin').read_bytes()
out=fwsc.armar_paquete(p,f.armar(app),p.ident)
q=fwsc.Paquete(out);g=fwsc.Flash(q.flash());assert g.app()==app
assert all(p.datos(e)==q.datos(q.entrada(e['type'])) for e in p.ents if e['type'])
(d/'build/fm1/bubba-rack.fwsc').write_bytes(out)
