"""Read-only observation of the active fire profile's recoil values."""
import json,struct
from pathlib import Path
from current_layout import Layout
from probe_layout_20261124 import CurrentBindings
s=json.loads(Path('build/update24-readonly/session.json').read_text(encoding='utf-8-sig'));l=Layout(s['sourceDump']);b=CurrentBindings(l)
try:
 holder=int(s['fireHolderKlass'],0);mirror=l.memory.q(l.memory.q(holder+0xf8));offsets={}
 for row in s['liveFields'].split(';'):
  k,off,name=row.split(',',2)
  offsets[(int(k),name)]=int(off)
 profile=l.number(mirror+offsets[(holder,s['fireHolderKlassField'])])<<3
 if l.name(profile)!='ru/rustme/network/gun/FireProfilePacketData':raise ValueError('Active profile type mismatch')
 klass=int(s['fireProfileKlass'],0)
 fields=['hipPitchModifier','hipYawModifier','hipKick','adsPitchModifier','adsYawModifier','adsKick']
 values={name:l.number(profile+offsets[(klass,name)],'<f') for name in fields}
 text=l.number(profile+offsets[(klass,'weaponId')])<<3
 if l.name(text)!='java/lang/String':raise ValueError('Weapon identifier type mismatch')
 a=l.number(text+20)<<3;n=l.number(a+12);coder=l.number(text+16,'<B')
 if n>128 or coder>1:raise ValueError('Weapon identifier bounds')
 weapon=l.memory.read(a+16,n).decode('utf-16-le' if coder else 'latin1') if n else ''
 report={'weapon':weapon,'values':values,'zero':all(v==0 for v in values.values())}
 print(json.dumps(report))
finally:l.memory.close()
