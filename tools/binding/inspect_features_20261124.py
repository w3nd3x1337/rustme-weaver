import json,collections
from pathlib import Path
from current_layout import Layout
from probe_layout_20261124 import CurrentBindings
l=Layout("tools/binding/captures/update-20261124-15032-world/offsets.json");b=CurrentBindings(l)
def refs(o):
 for f in l.fields(l.name(o)):
  if f['access']&8 or not f['type'].startswith(('L','[')):continue
  try:
   v=l.ref(o,f['name'])
   if v:yield f['name'],v,l.name(v)
  except ValueError:pass
try:
 mc=b.client();local=l.ref(mc,'BJ');world=l.ref(l.ref(local,'ICb'),'abstract');players=l.array_list(l.ref(world,'nTc'));allentities=l.array_list(l.ref(world,'GTc'))
 print('entities',collections.Counter(l.name(o) for o in allentities if o));print('entityWrapper',[(n,t) for n,v,t in refs(l.ref(local,'ICb'))])
 rows=[];seen=set();queue=collections.deque([(mc,'mc',0),(local,'player',0)]+[(o,'enemy',0) for o in players if o!=local][:1])
 hitnames=set(json.loads(Path('build/update24-cp-roles.json').read_text())['ru/rustme/network/damage/HitMarkerKind'])
 while queue and len(seen)<2000:
  o,path,depth=queue.popleft()
  if o in seen or o==world:continue
  seen.add(o);name=l.name(o);children=list(refs(o));row={'path':path,'class':name,'object':hex(o),'refs':[(n,t,hex(v)) for n,v,t in children]};rows.append(row)
  if name in hitnames:print('HIT',path,name,row['refs'])
  if name=='it/unimi/dsi/fastutil/objects/Object2ObjectOpenHashMap':print('NBTMAP',path)
  for n,v,t in children:
   if t.startswith(('rustme/','ru/rustme/ui/')) and depth<4:queue.append((v,path+'.'+n,depth+1))
   if t=='java/util/ArrayList' and depth<3:
    try:
     items=l.array_list(v)
     if len(items)>128:continue
     if path.startswith('mc'):print('LIST',path+'.'+n,len(items),collections.Counter(l.name(x) for x in items if x))
     for i,x in enumerate(items):
      if x and l.name(x).startswith(('rustme/','ru/rustme/ui/')):queue.append((x,path+'.'+n+'['+str(i)+']',depth+1))
    except ValueError:pass
 Path('build/update24-objects.json').write_text(json.dumps(rows,indent=2),encoding='utf-8');print('objects',len(rows))
finally:l.memory.close()
