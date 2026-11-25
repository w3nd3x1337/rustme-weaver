"""Export exact resource-key -> atlas regions from the current icon cache."""
import argparse,json,struct,re
from pathlib import Path
from current_layout import Layout
from probe_layout_20261124 import CurrentBindings
p=argparse.ArgumentParser();p.add_argument('--out',type=Path,required=True);p.add_argument('--snapshot',type=Path,default=Path('tools/binding/captures/update-20261124-22816-world/offsets.json'));args=p.parse_args()
l=Layout(args.snapshot);b=CurrentBindings(l)
def text(o):
 if not o or l.name(o)!='java/lang/String':return ''
 coder=l.number(o+16,'<B');a=l.number(o+20)<<3;n=l.number(a+12)
 if coder>1 or n>256:return ''
 return l.memory.read(a+16,n).decode('utf-16-le' if coder else 'latin1') if n else ''
def floating(o,f,r):
 v=b.boxed(o,f);bits=((v>>r)|(v<<(32-r)))&0xffffffff
 return struct.unpack('<f',bits.to_bytes(4,'little'))[0]
try:
 name='ru/rustme/ui/icon/cache/6009327443';mirror=b.mirror(name);rows={}
 for root in ['Urd']:
  f=next(f for f in l.schemas[name]['fields'] if f['name']==root and f['access']&8)
  lane=l.number(mirror+f['offset'])<<3;mp=l.ref(lane,'Yrd');table=l.ref(mp,'table')
  if not table:continue
  n=l.number(table+12)
  if n>131072:raise ValueError('oversize cache')
  for i in range(n):
   node=l.number(table+16+i*4)<<3
   for _ in range(64):
    if not node:break
    key=l.ref(node,'key');holder=l.ref(node,'value');node=l.ref(node,'next')
    if not key or l.name(key)!='rustme/686261282732':continue
    path=text(l.ref(key,'jfc'))
    match=re.fullmatch(r'textures/gui/icons/([a-z0-9_]+)\.png',path)
    if not match or not holder or l.name(holder)!='rustme/7143336129':continue
    sprite=l.ref(holder,'Vrd')
    if l.name(sprite)!='rustme/9309243738':continue
    atlas=l.scalar(sprite,'abstract','<I')
    u0,u1=sorted([l.scalar(sprite,'byte','<f'),l.scalar(sprite,'break','<f')])
    v0,v1=sorted([l.scalar(sprite,'boolean','<f'),l.scalar(sprite,'case','<f')])
    if not 0<atlas<100000 or not all(0<=v<=1 for v in [u0,u1,v0,v1]) or not 0<u1-u0<=.5 or not 0<v1-v0<=.5:continue
    rows[match[1]]={'path':path,'atlas':atlas,'uv':[u0,v0,u1,v1]}
 l.memory.validate_start(l.data['processStartUtcTicks'])
 if not rows:raise ValueError('No validated item icons')
 lines=[f"WEAVER_ICONS 2 {l.data['processId']} {l.data['processStartUtcTicks']}"]
 for key,row in sorted(rows.items()):lines.append(f"{key} {row['atlas']} "+' '.join(f'{v:.9f}' for v in row['uv']))
 args.out.write_text('\n'.join(lines)+'\n',encoding='utf-8')
 Path('build/update22816-icon-regions.json').write_text(json.dumps(rows,indent=2),encoding='utf-8')
 print(json.dumps({'icons':len(rows),'atlases':sorted(set(r['atlas'] for r in rows.values())),'sample':list(rows)[:8]}))
finally:l.memory.close()
